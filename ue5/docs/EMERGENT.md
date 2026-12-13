# EMERGENT — warstwa emergentna NEON-a

**Decyzja admina Marcusa (2026-12-13):** system ma być emergentny („Emergetna") — zachowania świata mają **wyłaniać się z interakcji** kodu, algorytmów i NEON-a, a nie być wyłącznie skryptowane.

## Model

Każdy system świata emituje sygnały 0..1 (pogoda, gatunki, karma, sejsmika, gospodarka, plotka, portale). **Reguła emergencji** mnoży sygnały kilku systemów naraz. Gdy iloczyn przekracza próg **0,35**, rodzi się **łańcuch emergentny** — zachowanie świata, którego żaden skrypt nie zapisał wprost; wynika ono ze stanu świata. Łańcuch wzmacnia się, gdy warunki trwają (zanik ×0,82 + siła ×0,45 na ewaluację), i wygasa poniżej 0,22. Maksymalnie 8 nowych łańcuchów na ewaluację.

Efekty łańcuchów są **ułamkową presją** na pola regionów (roślinność, zagrożenie, magia, neon, ceny, fitness gatunków): presja kumuluje się i dopiero po przekroczeniu 1,0 zmienia pole o ±1 — świat zmienia się stopniowo, jak żywy organizm, nie skokowo.

Każdy łańcuch jest rejestrowany w **księdze decyzji** (Algorithmic Responsibility) jako decyzja typu `emergent_event` z przesłankami (które sygnały go zrodziły), a **SCI** weryfikuje twierdzenie „łańcuch EMG-XXXX istnieje i ma przesłanki" (fałszywy łańcuch → werdykt *refuted* + korekta). **Q-BRAIN** prognozuje trajektorie intensywności i kandydatów do narodzin (`GET /emergent/forecast`).

## Reguły (10)

| Reguła | Interakcja systemów | Wyłonione zachowanie |
|---|---|---|
| `neon_storm_wolf_hunts` | burza neonowa × fitness wilków × noc | Nocne polowania wilków neonowych |
| `drought_rumor_migration` | susza × plotka × bogactwo regionu | Migracje za plotką o bogactwie |
| `quake_bad_karma_bounty_wave` | sejsmika × zła karma × nagrody | Fala łowców nagród po wstrząsie |
| `firefly_magic_bloom` | świetliki × magia × deszcz | Zakwit świetlików runicznych (mana) |
| `golem_quake_guardians` | sejsmika × fitness golemów | Golemy strażnicy po wstrząsie |
| `raven_rumor_spread` | kruki × plotka × noc (globalna) | Krucza poczta plotek |
| `good_karma_trade_boom` | dobra karma × bogactwo | Rozkwit handlu dobrej karmy |
| `scarcity_conflict` | niedobór × zagrożenie × zła karma | Konflikty o zasoby |
| `portal_isolation_drift` | izolacja portali × magia | Dryf izolacji portalowej |
| `rain_regrowth` | deszcz × roślinność | Odrodzenie po deszczu |

## Przykłady łańcuchów (test na kopii stanu, 2026-12-13)

- Bazowa ewaluacja (pokolenie 4): 8 łańcuchów, m.in. `rain_regrowth` w kilku regionach, `firefly_magic_bloom`, `scarcity_conflict`.
- Po czynie `KilledInnocent` (Kraków) + wstrząsie 6,5 w Krakowie + ewolucji:
  - `golem_quake_guardians` Kraków 0,869 — golemy wstają jako strażnicy ruin;
  - `quake_bad_karma_bounty_wave` Kraków 0,682 — łowcy nagród ściągają do regionu;
  - `rain_regrowth` ×4, `firefly_magic_bloom` ×2.
  - Zarejestrowano 8 decyzji (DEC-000008…015); wszystkie twierdzenia SCI: *supported*.
- Kontrola negatywna: fałszywy łańcuch EMG-9999 → SCI *refuted* + korekta w dzienniku błędów.

## Implementacje (ten sam model, trzy silniki)

- **Rdzeń NEON-a** (`neon-core-server/emergent.py`): źródło prawdy. Endpointy `GET /emergent`, `POST /emergent/evaluate`, `GET /emergent/forecast`. Ewaluacja automatycznie po ewolucji (`POST /evolve`). Czat admina rozumie słowa: *emergencja, łańcuch, wyłania*.
- **Unity** (`Assets/Scripts/NEON/EmergentSystem.cs`): lokalna symulacja tych samych reguł (sygnały z WeatherSystem, KarmaSystem, SeismicSystem, WorldMap, ReputationSystem, liczników stworzeń). Konsumenci: `NeonWolfAI` (agresja), `Market` (ceny), `ReputationSystem` (tempo plotek). Zapis w `PlayerSaveData` (`emergentChainRuleIds/Scopes/Intensities`). Klient rdzenia: `FetchEmergent`, `ReportEmergentEvaluation`.
- **UE5** (`Source/LastNeon/Emergent/`): `UEmergentSubsystem` (UWorldSubsystem, ewaluacja co 30 s + reakcja na wstrząs i zmianę pogody). Online synchronizuje się z rdzeniem (GET/POST /emergent), offline symuluje lokalnie. Konsumenci: `NeonWolfAIController::ComputeAggression`, `MarketComponent::GetBuyPrice`, `ReputationSubsystem::PropagateRumors`. Narodziny łańcuchów ogłasza głos NEON-a (`OnNeonMessage`).

## Ograniczenia

- Klienci Unity/UE5 nie są skompilowani w tym środowisku (brak edytorów) — weryfikacja statyczna (bilans nawiasów, zgodność API). Kompilacja czeka na komputer chmurowy.
- Sygnały klientów są przybliżeniem sygnałów rdzenia (np. pogoda UE5 jest globalna z lokalnością regionu gracza; plotka UE5 aproksymowana reputacją).
- Rdzeń ewaluuje emergencję przy ewolucji i na żądanie; klienci co 30 s — w trybie online rdzeń jest źródłem prawdy, klienci tylko prezentują i konsumują mnożniki.
- Rzeczywisty `world-state.json` migruje do schematu z kluczem `emergent` przy pierwszym starcie serwera po tej zmianie (testy robiono na kopii).
