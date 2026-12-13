# Plan przeniesienia Last Neon na Unreal Engine 5

## Zasada

Beta webowa (HTML/WebGL) pozostaje grywalnym prototypem systemów.
Wersja UE5 budowana jest **od podstaw** jako natywna gra: ten sam świat
Meta Universum, te same systemy, grafika klasy UE5 (Lumen, Nanite,
Virtual Shadow Maps, Niagara).

## Mapowanie systemów: web → UE5

| System (beta web) | UE5 |
|---|---|
| Postać, joystick, klawiatura | `ALastNeonCharacter` + Enhanced Input (akcje w kodzie) |
| 3 kamery jednym przyciskiem | FPP/TPP/Izo w `ALastNeonCharacter::CycleCamera` |
| Zdrowie/głód/energia/mana | `USurvivalComponent` |
| XP, poziomy, punkty umiejętności/intelektu | `UProgressionComponent` |
| Klasy, podwójna klasa po 60 lvl, Marcus hybryda | `UProgressionComponent` + `UPlayerAccountSubsystem` |
| Los/moralność, reakcje świata | `UFateComponent` + `UNeonWorldSubsystem` |
| Destrukcja bez XP | `UDestructionComponent`, `ADestructibleActor` (+ Chaos Destruction w etapie świata) |
| Ekwipunek i hotbar | `UInventoryComponent`, `UHotbarWidget` |
| Konta i zapis postępu | `UPlayerAccountSubsystem`, `ULastNeonSaveGame` |
| HUD mobilnego MMORPG | `ALastNeonHUD` + widgety UMG (status, zadania, minimapa, hotbar) |
| NEON: ewolucja, wydarzenia, fabuła | `UNeonWorldSubsystem` ↔ zewnętrzny rdzeń NEON-a (API) |
| Dzień/noc wg zegara | `UNeonWorldSubsystem::UpdateSunAndMoon` + DirectionalLight/SkyAtmosphere |
| 30 FPS, tylko poziom | `ALastNeonGameMode` (SetMaxFPS) + Config (landscape) |
| Ekran startowy Amazing Legacy → tytuł → logowanie | UMG: WBP_Splash, WBP_Title, WBP_Login (Blueprinty na klasach C++) |

## NEON jako zewnętrzny rdzeń świata

NEON nie jest częścią kodu gry. Architektura docelowa:

- **Rdzeń NEON-a** (serwer poza grą): ewolucja gatunków, wydarzenia,
  analiza czynów graczy, dostrajanie fabuły, samokrytycyzm decyzji,
  czat z adminem Marcusem. Rdzeń uczy się maszynowo na danych rozgrywki.
- **Gra (UE5)**: `UNeonWorldSubsystem` wysyła czyny graczy (`POST /deed`)
  i pobiera stan świata (`GET /world-state`): pokolenie, gatunki, regiony,
  wydarzenie dnia, zadania losu. Adres rdzenia: `NeonCoreEndpoint`.
- **Offline/beta**: bez rdzenia gra prowadzi lokalną symulację według tych
  samych reguł (ewolucja z samokrytycyzmem 3 wariantów, wydarzenia dzienne).
- **Multiplayer**: dedicated server UE5 synchronizuje stan świata z rdzeniem
  NEON-a; wszyscy gracze widzą ten sam świat, ale losy i część zadań
  różnią się zależnie od wyborów (zadania wspólne + zadania losu).

## Multiplayer (etap 3)

- Dedicated server (Linux/Windows) z replikacją: postacie, destrukcja,
  ekwipunek, zadania. Komponenty przygotowane pod replikację (statystyki
  w komponentach, zdarzenia przez delegaty).
- Konta online: backend REST (rejestracja, logowanie, zapis w chmurze)
  zastępujący lokalny `UPlayerAccountSubsystem` przy zachowaniu interfejsu.
- Serwery per kraj Meta Universum (start: Polska), w przyszłości Europa.

## Roadmapa

1. **Prototyp UE5** — mapa Bielska-Białej (World Partition), postać, HUD,
   destrukcja, zapis, Dom NEON-a.
2. **Świat** — cała Polska, lokacje, NPC ocalali, rynek, zadania, pogoda,
   Chaos Destruction, Niagara (neon, runy, burze).
3. **NEON online** — rdzeń świata na serwerze, ewolucja i fabuła na żywo.
4. **Multiplayer** — dedicated server, konta online, testy obciążenia.
5. **Sklepy** — App Store i Google Play; wersja webowa zostaje jako demo.

## Uwagi wydajnościowe

- Cel: stabilne 30 FPS na telefonach — Lumen w trybie mobilnym,
  Nanite dla ruin, HLOD, limity cieni i cząsteczek Niagara per poziom jakości.
- Poziomy jakości grafiki (Niska/Średnia/Wysoka/Ultra) w ustawieniach gry
  mapowane na Scalability Groups UE5.
