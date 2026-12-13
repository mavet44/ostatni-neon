# Last Neon — multiplayer (UE5)

Architektura sieciowa Last Neon: **serwer dedykowany UE5 jest autorytetem
świata**, a **rdzeń NEON-a** (`neon-core-server`, port 8777) pozostaje
osobnym procesem, z którym łączy się **wyłącznie serwer gry**. Klienci
(gracze) rozmawiają tylko z serwerem gry (port 7777/UDP) i nigdy nie mają
bezpośredniego dostępu do rdzenia NEON-a.

```
Gracz (klient UE5) ──7777/UDP──► Serwer dedykowany UE5 (autorytet)
                                       │ 8777/TCP (HTTP, tylko serwer gry)
                                       ▼
                                  Rdzeń NEON-a (neon-core-server)
                                  /deed /world-state /evolve
                                  /earthquake /admin/messages
```

Ten sam kod działa w trzech trybach bez zmian w logice gry:

- **Single-player** — lokalny gracz ma autorytet, wszystko zachowuje się jak dotąd.
- **Listen server (PIE/host)** — host jest jednocześnie serwerem i graczem.
- **Serwer dedykowany** — osobny proces `LastNeonServer` (target `Server`),
  bez renderingu i UI; gracze dołączają jako klienci.

Zasada przewodnia: **mutacje stanu gry wykonuje tylko autorytet**
(`HasAuthority()`), klienci dostają wyniki przez replikację i odświeżają
UI przez `OnRep` oraz te same delegaty co w single-playerze.

## Co replikujemy i dlaczego

| Obiekt | Replikowane dane | Dlaczego |
|---|---|---|
| `USurvivalComponent` | Health/MaxHealth, Hunger/MaxHunger, Energy/MaxEnergy, Mana/MaxMana (`OnRep_Health` → `OnHealthChanged`, wykrycie śmierci → `OnDied`) | Paski statystyk u właściciela i nad innymi graczami; głód/regeneracja liczone tylko na serwerze |
| `UFateComponent` | `MoralityScore` (`OnRep` → `OnFateChanged`) | UI losu i reakcje świata u klientów; `DeedHistory` celowo **nie** replikowana — historia czynów żyje na serwerze (zapis + rdzeń NEON-a) |
| `UInventoryComponent` | `ReplicatedResources` — lustrzana `TArray<FLastNeonItemSlot>` (`OnRep` odbudowuje `Resources` i hotbar), `SelectedHotbarIndex` (`COND_OwnerOnly`) | `TMap` nie replikuje się w UE5 bezpośrednio; hotbar budowany lokalnie z zasobów, więc nie wymaga replikacji |
| `UDestructionComponent` | `Durability`, `MaxDurability` | Widok uszkodzeń u klientów; zniszczenie i przyznanie zasobów rozstrzyga serwer |
| `ABuildingPieceActor` | `PieceType` (`OnRep` odtwarza światło ogniska i tag „Fire”), `ReplicatedStoredResources` (lustrzana tablica skrzyni), `ReinforcementLevel` | Budowle widzą wszyscy; zawartość skrzyni i transfery waliduje serwer |
| `ADestructibleActor` | `bDestroyedState` (`OnRep` → widoczność/kolizja) | Drzewa/ruiny znikają i respawnują się spójnie u wszystkich |
| `ALastNeonPlayerState` | `AccountName`, `bIsAdminAccount`, `FatePath`, `MoralityScore`, `PlayerLevel`, `CurrentRegion` | Publiczny stan gracza: tablica graczy, UI losu, znaczniki regionów; ustawia wyłącznie serwer |
| `ACharacter` (postać) | Ruch (wbudowana replikacja `CharacterMovementComponent`) | Pozycje graczy w świecie |

Komponenty ustawiają `SetIsReplicatedByDefault(true)`, aktorzy świata
`SetReplicates(true)` (statyczne budowle/obiekty: `SetReplicateMovement(false)`).

### Wzorzec lustrzanej tablicy (TMap)

UE5 nie wspiera replikacji `TMap` bezpośrednio. Tam, gdzie gra używa mapy
zasobów (`InventoryComponent::Resources`, `BuildingPieceActor::StoredResources`),
serwer utrzymuje lustrzaną tablicę `TArray<FLastNeonItemSlot>` w stałej
kolejności enum `ELastNeonResource` (maks. 8 wpisów). Po każdej mutacji
serwer odświeża tablicę (`RefreshReplication()` / `RefreshStoredReplication()`);
klient w `OnRep` odbudowuje z niej mapę i pochodny hotbar. Mapa pozostaje
źródłem prawdy na serwerze i formatem zapisu (`SaveGame`) — replikacja jest
tylko kanałem transportu.

### Mutacje tylko na autorytecie

- `SurvivalComponent`: Tick (głód, regeneracja) i `ApplyDamage/Heal/Eat/RestoreAll`
  działają tylko na autorytecie. `SpendEnergy/SpendMana` na kliencie wykonują
  wyłącznie sprawdzenie dostępności (predykcja sprintu/czaru) bez mutacji —
  prawdziwy wydatek zatwierdza serwer.
- `FateComponent::RegisterDeed`: klient jest ignorowany (log ostrzeżenia) —
  czyny waliduje i rejestruje serwer, po czym zgłasza je rdzeniowi NEON-a
  (`/deed`) przez `NeonWorldSubsystem` działający na serwerze.
- `InventoryComponent`: `AddResource/ConsumeResource` tylko serwer.
  Wybór slotu hotbara idzie przez Server RPC `ServerSelectHotbarSlot`.
- `DestructionComponent::ApplyDestructionDamage/RepairDurability/ResetDestruction`:
  tylko serwer (zasoby, czyny winne, respawn).
- `BuildingPieceActor`: `InitializePiece`, aura ogniska, `CookAndEat`,
  `Deposit/Withdraw`, naprawy i wzmocnienia — tylko serwer.

## Serwer, sesja i regiony

- **Target serwera**: `Source/LastNeonServer.Target.cs` (`TargetType.Server`,
  moduł `LastNeon`) — ten sam kod gry, bez renderingu.
- **`ALastNeonGameSession`** (tylko serwer): `MaxPlayers = 64`,
  `ServerName = "Last Neon — Meta Universum (Polska)"`, logowanie wejść/wyjść
  (`PostLogin/PostLogout`), walidacja travela (`CanServerTravel` — tylko mapa
  świata i znane regiony) oraz `TravelToRegion(ELastNeonRegion)`.
- **Travel między regionami**: świat to jedna mapa
  `/Game/Maps/L_Poland_MetaUniversum` (docelowo World Partition); region
  wybiera opcja URL, np. `/Game/Maps/L_Poland_MetaUniversum?Region=Krakow`.
  `ServerTravel` przenosi całą sesję razem z klientami. Region z URL odczytuje
  `ALastNeonGameSession::ParseRegionOption`. Przyszłość: osobne serwery per
  kraj Meta Universum z travelami między nimi — opcja `Region` i PlayerState
  już to przygotowują.
- **`ALastNeonPlayerState`**: serwer wypełnia go w `GameMode::OnPostLogin`
  z konta (nazwa, admin, region startowy) i odświeża los/poziom z komponentów
  (`UpdateFromComponents`) po wczytaniu zapisu.

## Konta

Beta działa na kontach lokalnych (`PlayerAccountSubsystem`, zapis na urządzeniu
gracza). W multiplayerze serwer przyjmuje tożsamość z konta przy logowaniu
i zapisuje ją w PlayerState — klient nie może sam ustawić `bIsAdminAccount`
ani nazwy konta (metody PlayerState mają strażnika autorytetu). Produkcja:
ten sam interfejs podepnie backend kont REST (weryfikacja hasła i token sesji
po stronie serwera), a zapis postępu przeniesie się z lokalnego `SaveGame`
na serwer — patrz `docs/UE5_PLAN.md`.

## Bezpieczeństwo

- **Serwer jest jedynym autorytetem**: zasoby, czyny, obrażenia, budowanie
  i transfery ze skrzyń zatwierdza serwer. Zmodyfikowany klient nie może
  dodać sobie zasobów ani poprawić losu — jego wywołania mutacji są ignorowane.
- **Rdzeń NEON-a jest nieosiągalny dla klientów**: adres rdzenia zna tylko
  serwer gry (`-NeonCore=...` / `NeonCoreEndpointOverride` w GameMode).
  Port 8777 powinien być otwarty wyłącznie lokalnie (127.0.0.1) lub w sieci
  prywatnej serwera — nigdy publicznie.
- **Admin tylko z konta Marcusa**: `bIsAdminAccount` ustawia serwer z konta;
  komendy admina (np. trzęsienia ziemi, czat z NEON-em) muszą sprawdzać tę
  flagę po stronie serwera, nie na kliencie.
- **Czyny walidowane serwerowo**: NEON dostaje czyny wyłącznie od serwera gry
  (`/deed`), po walidacji zdarzenia w świecie (trafienie, pomoc, kradzież).

## Uruchomienie serwera dedykowanego

1. Zbuduj target serwera (wymaga komputera/chmury z UE5):

   ```
   UnrealBuildTool LastNeonServer Win64 Development -Project=LastNeon.uproject
   ```

   (platforma docelowa: Win64/Linux zależnie od hostingu).

2. Uruchom rdzeń NEON-a (osobny proces, port 8777):

   ```
   python3 neon-core-server/neon_core_server.py
   ```

3. Uruchom serwer gry z adresem rdzenia:

   ```
   LastNeonServer /Game/Maps/L_Poland_MetaUniversum -log -NeonCore=http://127.0.0.1:8777
   ```

   Bez `-NeonCore=` serwer użyje domyślnego adresu z `NeonWorldSubsystem`
   (`http://127.0.0.1:8777`) albo wartości `NeonCoreEndpointOverride` z GameMode.

4. Porty: **7777/UDP** — gracze (publiczny), **8777/TCP** — rdzeń NEON-a
   (tylko lokalnie/sieć prywatna). Tick sieci serwera: 30/s
   (`NetServerMaxTickRate=30` w `Config/DefaultEngine.ini`, zgodnie z 30 FPS gry).

5. Gracz dołącza z klienta: `open <adres-serwera>:7777` (konsola) lub przez
   przyszłą przeglądarkę serwerów.

## Testy

- **PIE listen server**: w edytorze Play → Number of Players: 2+, Net Mode:
  „Play As Listen Server”. Sprawdź: paski statystyk drugiego gracza, hotbar
  po zebraniu zasobów, zniszczenie drzewa widoczne u obu, skrzynia, los
  po czynie winnym.
- **Serwer dedykowany + 2 klientów**: uruchom `LastNeonServer`, połącz dwóch
  klientów (`open 127.0.0.1:7777`). Sprawdź logi sesji (wejścia/wyjścia),
  travel: `TravelToRegion` z konsoli serwera/BP i ponowny spawn klientów.
- **Rdzeń NEON-a**: przy działającym `neon-core-server` wykonaj czyn
  (np. zniszcz cudzą własność) i sprawdź `GET /world-state` — moralność
  gracza powinna się zmienić; klient bez serwera nie ma wpływu na rdzeń.
- **Single-player**: zwykły Play bez sieci — zachowanie identyczne jak przed
  zmianami (autorytet lokalny).

## Ograniczenia obecnego etapu

- **Brak Server RPC akcji gracza**: atak, czar, jedzenie, interakcje
  i budowanie (`BuildingComponent::BuildAt`) wywołują dziś mutacje lokalnie.
  Na czystym kliencie strażnicy autorytetu je zignorują — akcje trzeba
  przenieść za Server RPC z walidacją serwerową (trafienie, zasięg, koszt).
  Do tego czasu pełna rozgrywka sieciowa działa na listen-hoście;
  klient dedykowany widzi świat i statystyki, ale jego akcje nie zmieniają
  jeszcze stanu gry. Jedyny RPC na tym etapie: `ServerSelectHotbarSlot`.
- **Predykcja wydatków**: `SpendEnergy/SpendMana` na kliencie tylko sprawdzają
  dostępność; serwer nie weryfikuje jeszcze kosztu sprintu/czaru.
- **Progression/Quest/Crafting nie replikują się** (poziom pokazuje PlayerState;
  XP, zadania i artefakty są na razie lokalne/serwerowe w zapisie). Kolejny
  etap: replikacja `COND_OwnerOnly` dla właściciela.
- **Konta i zapis są lokalne** (beta): serwer dedykowany nie ma jeszcze
  backendu kont ani serwerowego zapisu postępu per gracz.
- **Brak przeglądarki serwerów i matchmakingu** (OnlineSubsystem/Steam/EOS —
  etap produkcyjny); dołączanie przez adres IP.
- **Travel przenosi całą sesję** (jeden serwer = jeden region naraz);
  niezależne podróże graczy między regionami wymagają osobnych serwerów
  per region/kraj (przyszłość Meta Universum).
- **AI i pogoda** (wilki, golemy, WeatherSubsystem, SeismicSubsystem) działają
  na serwerze w ramach autorytetu świata, ale ich replikacja wizualna
  (animacje, efekty) nie była przedmiotem tego etapu.
