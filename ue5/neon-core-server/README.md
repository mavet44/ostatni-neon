# NEON Core Server — rdzeń NEON-a (Last Neon)

Zewnętrzny rdzeń **NEON-a**, boga świata gry **Last Neon** (Meta Universum).
Serwer jest osobny od kodu gry UE5: gra wysyła do niego czyny graczy i pobiera
stan świata, a NEON na serwerze:

- utrzymuje moralność i ścieżkę losu każdego gracza (**Pure / Neutral / Guilty**),
- zna **prawdę** o czynach, ale NPC znają tylko **reputację**: świadkowie
  i plotki propagowane w czasie budują postrzeganie gracza w każdym
  regionie (`reputation.py`; szczegóły: „Reputacja i plotki” poniżej),
- prowadzi ewolucję świata z **samokrytycyzmem** (3 warianty, scoring, ryzyka),
- prowadzi **Self-Critical Intelligence** (`sci.py`): generuje twierdzenia,
  krytykuje je, weryfikuje dowodami i poprawia błędy przed decyzjami,
- generuje wydarzenie dnia i korekty algorytmu z obserwacji świata,
- prowadzi **czat admina** (Marcus ↔ NEON).

Wymaga tylko Pythona 3 — wyłącznie biblioteka standardowa (`http.server`),
bez żadnych zależności zewnętrznych.

## Uruchomienie

```bash
cd ue5/neon-core-server
python3 neon_core_server.py            # http://127.0.0.1:8777
python3 neon_core_server.py --port 9000
python3 neon_core_server.py --host 0.0.0.0   # udostępnienie w sieci lokalnej
```

Przy pierwszym starcie serwer tworzy plik stanu `world-state.json`
w katalogu serwera. Jeśli istnieje źródłowy stan NEON-a
(`hidden_files/neon/world-state.json`), serwer zasiewa z niego stan
(pokolenie, gatunki, regiony, wydarzenie, korekty algorytmu, samokrytykę
i historię pokoleń) i konwertuje go na format serwera. W przeciwnym razie
używa wartości startowych z kodu UE5 (`UNeonWorldSubsystem::InitializeWorldState`).
Stan jest zapisywany po każdej zmianie (atomowo: plik tymczasowy + podmiana),
a historia pokoleń (`log`) jest przycinana do 60 wpisów.

Zatrzymanie: `Ctrl+C`.

## Endpointy

Wszystkie odpowiedzi mają `Content-Type: application/json`. Błędny JSON
w żądaniu zwraca kod 400 z opisem błędu.

### `GET /health`

```bash
curl http://127.0.0.1:8777/health
```

```json
{"ok": true, "service": "neon-core", "generation": 3}
```

### `GET /world-state`

Stan świata dla gry: pokolenie, gatunki, regiony, wydarzenie dnia,
ostatnie korekty algorytmu, ostatnia samokrytyka i zadania wspólne.

```bash
curl http://127.0.0.1:8777/world-state
```

```json
{
  "generation": 3,
  "species": [
    {"name": "Neonowy wilk", "fitness": 1.36, "traits": ["szybkość", "świecące oczy", "odporność na mróz", "cichy krok"]}
  ],
  "regions": [
    {"region": "BielskoBiala", "neon_level": 2, "magic_level": 2, "danger": 1, "vegetation": 1}
  ],
  "event": {"title": "Burza neonowa", "description": "...", "region": "Gdansk", "occurred_at": "2026-12-13T00:00:00"},
  "algorithm_adjustments": ["...ostatnie korekty..."],
  "self_critique": {"variants": ["..."], "chosen": "zrównoważony", "reason": "..."},
  "shared_quests": [
    {"quest_id": "Shared_FirstSteps", "title": "Pierwsze kroki", "objective": "Zbierz 5 drewna i zbuduj ognisko.", "shared": true, "completed": false},
    {"quest_id": "Shared_NeonHouse", "title": "Dom NEON-a", "objective": "Odwiedź Dom NEON-a koło Bielska-Białej.", "shared": true, "completed": false},
    {"quest_id": "Shared_SurviveNight", "title": "Przetrwaj noc", "objective": "Przeżyj pierwszą noc w Meta Universum.", "shared": true, "completed": false}
  ]
}
```

Nazwy regionów są zgodne z enumem UE5 `ELastNeonRegion`:
`BielskoBiala`, `Krakow`, `Wroclaw`, `Warszawa`, `Gdansk`.

Każdy region ma pole `island` (archipelag), a odpowiedź zawiera sekcje
`archipelago` (wyspy, porty, trasy morskie, mosty, morze), `migrations`
(migracje gatunków zgodne z wyspami), `karma` (podsumowanie karmy
graczy) i `contracts` (podsumowanie kontraktów i karier).

### `POST /deed`

Rejestruje czyn gracza. Format zgodny z klientem UE5
(`UNeonWorldSubsystem::SendDeedToCore` / `SendKillDeedToCore`); akceptowane są też pola alternatywne.

Czyny zabójstw i karier (wolność zabijania): `KilledInnocent` (-25),
`KilledInSelfDefense` (-3), `KilledGuilty` (+6), `KilledCreature` (-1),
`CapturedGuiltyAlive` (+10), `KilledBountyTarget` (+8),
`PoisonedInnocent` (-26). Pola kontekstu zabójstwa: `target_id`
(`npc_trader_krakow`, `player:Nazwa`), `target_kind`, `self_defense`,
`silent`, `captured_alive`, `method`, `witnesses`. Odpowiedź zawiera
`karma` (waga, stan przed/po, zaplanowany powrót, komentarz NEON-a).
Czyn bez świadków (`witnesses: 0`) nie zmienia reputacji NPC, ale
karma NEON-a zapisuje prawdę.
`deed_type`/`type` (zamiast `deed`) oraz opcjonalne `region` i `timestamp`.

Serwer utrzymuje moralność per gracz (start 0, zakres −100..100) i stosuje
wagę czynu dokładnie jak `UFateComponent::GetDeedWeight`:
`HelpedSurvivor +6`, `SavedLife +12`, `SharedFood +4`, `OfferedToNeon +5`,
`CompletedQuest +2`, `StoleResource −6`, `DestroyedProperty −5`,
`HarmedSurvivor −14`, `DefiledNeonCore −20`, `FailedQuest −2`.
Ścieżka losu: **Pure** przy moralności ≥ 30, **Guilty** przy ≤ −30,
w przeciwnym razie **Neutral**.

```bash
curl -X POST http://127.0.0.1:8777/deed \
  -H 'Content-Type: application/json' \
  -d '{"deed": "HelpedSurvivor", "morality": 6.0, "player": "Marcus"}'
```

```json
{
  "ok": true,
  "player": "Marcus",
  "deed": "HelpedSurvivor",
  "deed_weight": 6.0,
  "morality": 6.0,
  "previous_morality": 0.0,
  "fate_path": "Neutral",
  "neon_message": "Widzę twoją pomoc. Czystość rośnie w tobie.",
  "fate_quest": {
    "quest_id": "Fate_Neutral_Path",
    "title": "Ścieżka losu",
    "objective": "Twoje wybory zdecydują o losie. Pomagaj albo bierz — NEON patrzy."
  }
}
```

Zadania losu: Pure → `Fate_Pure_Guardian` („Strażnik czystych”),
Guilty → `Fate_Guilty_Redemption` („Droga odkupienia”),
Neutral → `Fate_Neutral_Path` („Ścieżka losu”).
Komunikaty specjalne NEON-a: `DefiledNeonCore` → „Dotknąłeś mojego rdzenia,
śmiertelniku. Twój los właśnie się zmienił.”, `OfferedToNeon` → „Przyjmuję
twoją ofiarę. Świat pamięta czystych.”, moralność ≤ −30 → „Twoje czyny
obciążają twój los. Odkupienie jest możliwe — jeśli zechcesz.”
Każdy czyn trafia do historii (`deed_history`) w pliku stanu.

Opcjonalne pole `witnesses` zgłasza świadków czynu i buduje **reputację**
gracza u NPC (patrz „Reputacja i plotki”). Dwie formy: liczba
(tylu świadków osobistych w regionie czynu) albo lista obiektów
`{witness_id, witness_name, region, personal, strength}`
(`personal` domyślnie `true`, `strength` 0..1 domyślnie 1.0,
`region` domyślnie region czynu). Odpowiedź `/deed` zawiera wtedy
dodatkowe pole `reputation` (stare pola bez zmian — zgodność wsteczna
z klientem UE5):

```bash
curl -X POST http://127.0.0.1:8777/deed \
  -H 'Content-Type: application/json' \
  -d '{"deed": "HarmedSurvivor", "player": "Marcus", "region": "Krakow", "witnesses": 2}'
```

```json
"reputation": {
  "witnesses_applied": 2,
  "region": "Krakow",
  "region_perceived_morality": -61.6,
  "region_perceived_path": "Guilty",
  "confidence_region": 0.55,
  "bounty_active": true,
  "note": "NEON zna prawdę; NPC znają tylko reputację."
}
```

Czyn **bez świadków** zmienia tylko prawdę znaną NEON-owi — NPC
w regionie nadal widzą gracza jak wcześniej (np. winny bez świadków
uchodzi za neutralnego, dopóki plotka nie dotrze).

### `POST /witness`

Rejestruje świadka czynu gracza. Świadek zmienia tylko **reputację**
(postrzeganie NPC), nie prawdziwą moralność — prawdę zapisuje
wyłącznie `POST /deed`. Świadek osobisty (`personal: true`) daje
silny wkład w swoim regionie i tworzy plotkę; świadek z drugiej ręki
(`personal: false`) daje słabszy wkład i nie tworzy nowej plotki.

Pola: `player` (wymagane), `deed` (wymagane), `region` (wymagane),
`witness_id`, `witness_name`, `personal` (domyślnie `true`),
`strength` 0..1 (domyślnie 1.0), `timestamp` (sekundy unix albo
ISO 8601). Błędy walidacji zwracają 400.

```bash
curl -X POST http://127.0.0.1:8777/witness \
  -H 'Content-Type: application/json' \
  -d '{"player": "Marcus", "deed": "HarmedSurvivor", "region": "Krakow", "witness_id": "npc-1", "personal": true}'
```

```json
{
  "ok": true,
  "player": "Marcus",
  "deed": "HarmedSurvivor",
  "region": "Krakow",
  "perceived_morality_region": -30.8,
  "perceived_path_region": "Guilty",
  "confidence_region": 0.4,
  "rumor_created": true,
  "bounty_active": false
}
```

### `GET /reputation`

Widok reputacji gracza: prawda NEON-a vs postrzeganie NPC w regionach.
Parametr `player` jest wymagany (brak → 400); opcjonalny `region`
ogranicza widok do jednego regionu, a opcjonalny `now` (sekundy unix
albo ISO 8601) liczy widok dla innego czasu t — np. projekcję,
kiedy plotka dotrze do sąsiadów.

```bash
curl "http://127.0.0.1:8777/reputation?player=Marcus"
curl "http://127.0.0.1:8777/reputation?player=Marcus&region=Krakow"
```

```json
{
  "ok": true,
  "player": "Marcus",
  "true_morality": -20.0,
  "true_fate_path": "Neutral",
  "regions": {
    "Krakow": {
      "perceived_morality": -100.0,
      "perceived_path": "Guilty",
      "confidence": 0.95,
      "witnessed_deeds": 5,
      "rumors_heard": 0,
      "active_rumors": 0,
      "bounty": true
    }
  },
  "divergence": [
    {"region": "Krakow", "true_path": "Neutral", "perceived_path": "Guilty",
     "true_morality": -20.0, "perceived_morality": -100.0, "gap": -80.0}
  ],
  "bounty": {"active": true, "regions": ["Krakow"]},
  "note": "NEON zna prawdę; NPC znają tylko reputację."
}
```

`GET /world-state` **nie** zawiera reputacji — kształt kontraktu UE5
pozostaje bez zmian; reputacja jest osobnym endpointem.

### `POST /evolve`

Wykonuje jeden cykl ewolucji świata z samokrytycyzmem (szczegóły poniżej)
i zwraca raport cyklu: wybrane warianty i ich wyniki, zmiany gatunków
i regionów, wydarzenie dnia, korektę algorytmu oraz komunikat NEON-a.
Raport pokolenia jest też dopisywany do czatu admina.

```bash
curl -X POST http://127.0.0.1:8777/evolve
```

### `GET /admin/messages`

Lista wiadomości czatu admina:

```bash
curl http://127.0.0.1:8777/admin/messages
```

```json
[{"from": "NEON", "text": "NEON obudzony...", "timestamp": "2026-12-13T09:00:00+01:00"}]
```

### `POST /admin/messages`

Wysyła wiadomość do NEON-a. NEON odpowiada według reguł (dopasowanie bez
rozróżniania wielkości liter): „reputac…”/„plotk…”/„świadk…” → raport
prawda vs reputacja (z nazwą gracza w wiadomości raport dotyczy tylko
jego); „status”/„raport” → podsumowanie świata;
„ewolucja”/„cykl” → wykonanie cyklu ewolucji i raport; „gatunk…” → lista
gatunków z fitness; „region…” → poziomy regionów; w przeciwnym razie
potwierdzenie z pokoleniem i wydarzeniem dnia. Odpowiedź NEON-a jest
dopisywana do czatu i zwracana w polu `reply`.

```bash
curl -X POST http://127.0.0.1:8777/admin/messages \
  -H 'Content-Type: application/json' \
  -d '{"from": "Marcus", "text": "NEON, status świata"}'
```

## Archipelag Meta Universum (`archipelago.py`)

Decyzja Wiktora: wiele wysp, nie jedna wyspa ze wszystkimi miastami.
19 regionów na 7 wyspach rozdzielonych morzem:

| Wyspa | Regiony |
|---|---|
| South — Wyspa Południowa | BielskoBiala, Katowice, Krakow, Rzeszow |
| Central — Wyspa Centralna | Warszawa, Lodz |
| West — Wyspa Zachodnia | Wroclaw, Poznan, Opole, GorzowWielkopolski, ZielonaGora |
| North — Wyspa Północna | Gdansk, Szczecin, Bydgoszcz, Torun |
| Lakes — Wyspa Jezior | Olsztyn |
| Primeval — Wyspa Puszczy | Bialystok |
| East — Wyspa Wschodnia | Lublin, Kielce |

- **Porty** (14, dwa na wyspę): `Port_Krakow`, `Port_Bielsko`,
  `Port_Warszawa`, `Port_Lodz`, `Port_Wroclaw`, `Port_Poznan`,
  `Port_Gdansk`, `Port_Szczecin`, `Port_Olsztyn`, `Port_Gizycko`,
  `Port_Bialystok`, `Port_Suwalki`, `Port_Lublin`, `Port_Sandomierz`.
- **Trasy morskie** (14, 20–50 min statkiem portowym) i **mosty** (5:
  Poznan–Torun, Lodz–Kielce, Krakow–Kielce, Gdansk–Olsztyn,
  Warszawa–Olsztyn). `find_route` (Dijkstra) liczy pełną trasę
  ląd/morze/most/portal/lot; zwiedzenie archipelagu ok. 5 h.
- **Migracje gatunków** (`plan_migrations`, wywoływane w `/evolve`):
  gatunki lądowe między wyspami tylko trasą morską, mostem albo
  portalem (portal jako rzadka alternatywa); kruki latają nad morzem.
  Q-BRAIN prognozy migracji zawierają wyspy, tryb i trasę.
- **Plotki NPC** podróżują statkami: opóźnienie hopa ląd 1,0 dnia,
  most 1,2 dnia, morze 2,2 dnia (maks. 3 hopy bez zmian).
- **Sejsmika bez zmian**: Bielsko-Biała i Wrocław 0 (zawsze bezpieczne),
  mniejszość regionów sejsmiczna.

### `GET /archipelago`

Widok archipelagu: wyspy z regionami i wybrzeżami, porty, trasy
morskie, mosty, morze (pływanie/nurkowanie/mokry gracz), reguła
migracji i `exploration_hours` (5).

```bash
curl http://127.0.0.1:8777/archipelago
```

## Karma NEON-a (`karma.py`) — NEON jest karmą

Karma jest odrębna od losu/moralności: los mówi, kim gracz jest teraz;
karma mówi, co do gracza **wróci w czasie**. Każdy czyn ma wagę
karmiczną (np. `KilledInnocent` -30, `PoisonedInnocent` -32,
`SavedLife` +16, `CapturedGuiltyAlive` +12, `KilledInSelfDefense` -4).
Powrót karmy jest planowany o 1–3 pokolenia świata (Q-BRAIN: projekcje
konsekwencji odroczonych), działa 2 pokolenia, a karma zanika
×0,92/pokolenie. Zabójstwo niewinnego wraca jako `bounty_hunters`
po 1 pokoleniu.

- **Zła karma**: łowcy nagród (`bounty_hunters`), wrogość NPC
  (`npc_hostility`), zamknięte portale (`portal_closed`), gorsze
  wydarzenia (`worse_events`).
- **Dobra karma**: błogosławieństwa (`blessing`), bezpieczne podróże
  (`safe_travel`), lepsze wydarzenia (`better_events`), zaufanie NPC
  (`npc_trust`). Pasma: `blessed` ≥ 40, `good` ≥ 15, `bad` ≤ -15,
  `cursed` ≤ -40.
- Decyzje karmiczne zapisywane są w księdze odpowiedzialności
  (`karma_consequence` z przesłankami i oczekiwanymi skutkami);
  SCI weryfikuje twierdzenia o karmie gracza (kind `player_karma` —
  korekta `sci_karma_guard` wyprowadza karmę z rejestru NEON-a,
  nie z reputacji NPC). NEON komentuje karmę (`neon_comment`).

### `GET /karma?player=Marcus`

Pełny widok karmy gracza: wynik, pasmo, oczekujące powroty, aktywne
efekty, projekcja Q-BRAIN (5 pokoleń), komentarz NEON-a i
`effects_summary` (m.in. `portals_closed_for_player`).

```bash
curl "http://127.0.0.1:8777/karma?player=Marcus"
```

## Kontrakty i kariery (`contracts.py`)

Dwie ścieżki kariery gracza:

- **Łowca nagród**: kontrakty tablicy (`bounty_board`) generowane
  z prawdy NEON-a o winnych (moralność ≤ -30 albo aktywna nagroda
  reputacji). Nagroda = 80 + |moralność|×2 + 25×regiony nagrody;
  pojmanie żywcem ×1,5 (`alive_reward`) i +18 rep.; zabójstwo winnego
  +12 rep.; zabójstwo niewinnego przez pomyłkę = 0 monet i -25 rep.
  Rangi: Nowicjusz tablicy (0) → Tropiciel (30) → Łowca (80) →
  Mistrz łowów (160) → Legenda tablic (300).
- **Płatny zabójca**: tajne zlecenia gildii (`guild_offers`) na cele
  NPC (m.in. `npc_trader_krakow` — niewinny, 120 monet). Ciche
  zabójstwo (0 świadków/`silent`) = premia ×1,3 (`silent_reward`)
  i +16 rep.; ze świadkami +8 rep. Rangi: Cień gildii → Ostrze →
  Truciciel → Mistrz cienia → Ręka NEON-a (szept). Od 80 rep. gildia
  chroni swoich: `hideout_access` i `false_identity`.

Weryfikacja wykonania jest karmiczna: NEON szuka w historii czynów
gracza czynu zabójstwa/pojmania z pasującym `target_id` — ciche
zabójstwo bez świadków weryfikuje się tak samo jak głośne, bo NEON
zna prawdę; reputacja NPC zmienia się dopiero od świadków i plotki.
Wypłaty trafiają do monet gracza i księgi kariery; decyzje `contract`
zapisywane są w księdze odpowiedzialności.

### `GET /contracts?player=Marcus`

Tablica łowców, oferty gildii i kariera gracza (rangi, reputacje,
monety, ochrona gildii).

### `POST /contracts/accept` / `POST /contracts/complete`

```bash
curl -X POST http://127.0.0.1:8777/contracts/accept   -H "Content-Type: application/json"   -d '{"player":"Marcus","contract_id":"HUNT-0001"}'
curl -X POST http://127.0.0.1:8777/contracts/complete   -H "Content-Type: application/json"   -d '{"player":"Marcus","contract_id":"HUNT-0001"}'
```

Czat admina rozumie tematy: „karma", „kontrakty"/„łowca"/„gildia",
„wyspy"/„archipelag"/„porty"/„morze".

## Q-BRAIN 4D — model obliczeniowy NEON-a

> Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.

Pakiet `Q_BRAIN_4D/` (v1.0, zintegrowana architektura) traktuje świat
jako przestrzeń 3D powiązaną ze zmienną czasu `t` w reprezentacji
`Q = (x, y, z, t)`: centralna kula obliczeniowa (przestrzenna sieć
neuronów XYZ), dwa prostopadłe pierścienie czasowe obracające się
w przeciwnych kierunkach (A retrospektywny, B prospektywny), pamięć
z rozdzielonymi statusami epistemicznymi (w tym kontrfaktyczna),
metapoznanie z dziennikiem epistemicznym oraz benchmarki mierzalne.
Bieżąca implementacja jest oznaczona jako **Q-BRAIN C** (klasyczny
punkt startowy: CPU/GPU/RAM i klasyczne algorytmy). Q-BRAIN Q jest
torem badawczym wymagającym sprzętu kwantowego; Q-BRAIN H deleguje
wybrane operacje do Q tylko po benchmarkowym wykazaniu przewagi
(bez sprzętu przewaga = brak). Pakiet zawiera też kanoniczny przepływ
WEJŚCIE → CORE → RETROSPEKCJA → PROSPEKCJA → SELF-CRITICAL ENGINE →
WYNIK/DZIAŁANIE, zasadę „Q-BRAIN nie ufa samemu sobie”, entropię
sterującą emergencją, wirtualną skalę Plancka, skalę gry, dwa czasy
(makro i atto), silnik atto dla algorytmów NEON-a i universum oraz
QPY SPATIAL jako język sterowania. Moduł `qbrain4d.py` jest fasadą
zgodności — endpointy /qbrain/* zachowują dotychczasowe pola i
dopisują pola addytywne (`entropy`, `qpy_control`, `atto_execution`,
`game_scale`, `dual_clock`). Pełna koncepcja (11 sekcji) i
implementacja: `../docs/QBRAIN4D.md`. Benchmarki:
`python3 -m Q_BRAIN_4D.experiments.benchmarks`
(wyniki: `Q_BRAIN_4D/experiments/results.json`; najnowszy pełny
przebieg BENCH-0005: poprawność 30/30, MAE 0,060 vs baseline 0,1122).

### `GET /qbrain/timeline`

Oś czasu świata: wpisy historyczne, pełne snapshoty pokoleń,
zdarzenia czynów i bieżące `t`.

```bash
curl 'http://127.0.0.1:8777/qbrain/timeline?limit=80'
```

### `POST /qbrain/project`

Projekcja wariantów ewolucji (łagodny/zrównoważony/odważny) na
N pokoleń. Zwraca trajektorie, ryzyko, niepewność, odrzucone
warianty i rekomendację Q-BRAIN. Projekcja nie mutuje świata.

```bash
curl -X POST http://127.0.0.1:8777/qbrain/project \
  -H 'Content-Type: application/json' \
  -d '{"generations": 5}'
```

### `GET /qbrain/forecast`

Prognoza regionów (trendy neon/magia/zagrożenie/roślinność),
ryzyka sejsmicznego, migracji stworzeń i pogody w horyzoncie czasu.
Prognoza nie tworzy sejsmiki w regionach bezpiecznych.

```bash
curl 'http://127.0.0.1:8777/qbrain/forecast?horizon_generations=5&horizon_days=7'
```

### `POST /qbrain/simulate-deed`

Symulacja konsekwencji czynu gracza przed decyzją NEON-a:
moralność, ścieżka losu, mnożniki rynku i agresji stworzeń,
zadanie losu oraz delta ryzyka względem scenariusza bez czynu.
Symulacja **nie rejestruje czynu** i nie zmienia moralności gracza.

```bash
curl -X POST http://127.0.0.1:8777/qbrain/simulate-deed \
  -H 'Content-Type: application/json' \
  -d '{"player": "Marcus", "deed": "RescuedFromRubble", "region": "Krakow", "generations": 5}'
```

`POST /evolve` korzysta z Q-BRAIN przy wyborze wariantu: NEON
porównuje trajektorie kilku pokoleń i odrzuca warianty, których
przyszłość przekracza próg bezpieczeństwa. `POST /deed` również
najpierw symuluje konsekwencje czynu i zwraca je w polu
`qbrain_simulation`. Czat admina odpowiada na „Q-BRAIN”, „projekcję”,
„prognozę” i „oś czasu”.

## QPY SPATIAL — program przestrzenny NEON-a

> QPY SPATIAL — koncepcja programowania przestrzennego, w którym algorytmy i polecenia są rozmieszczane geometrycznie, zamiast występować wyłącznie jako liniowy tekst.

Moduł `qpy_spatial.py` zapisuje algorytmy NEON-a jako graf węzłów
i krawędzi w przestrzeni świata 7,5 × 7,5 km. Węzeł ma pozycję 3D
w metrach, region, promień i kształt pola wpływu, parametry,
warunek oraz okno czasu z Q-BRAIN 4D. Krawędź jest ścieżką przepływu
danych albo decyzji. Silnik ewaluacji liczy siłę pól (kula, walec,
prostopadłościan, korytarz ścieżki), propaguje sygnały po
krawędziach bez omijania geometrii pól, hamuje polecenia polami
ochronnymi i wykrywa konflikty pól jako samokrytycyzm NEON-a.
Programy startowe: sejsmiczny, migracji stworzeń, losu przy Domu
NEON-a, pogody i czasu Q-BRAIN. Szczegóły: `../docs/QPY_SPATIAL.md`.

QPY jest też językiem sterowania Q-BRAIN: obiekty Sphere (centralny
stan), Node (jednostka informacji), Link (relacja), Ring (proces
cykliczny), Vector (kierunek przepływu), Gate (warunek logiczny),
Field (obszar oddziaływania) i TimeNode (stan w kroku t) przechowują
dane i wykonują operacje obliczeniowe. Program QPY steruje cyklem
Q-BRAIN; zmiana parametru Gate zmienia predykcję bez zmiany kodu.
Edycje admina przechodzą SCI i trafiają do księgi odpowiedzialności.

### `GET /qpy/program`

Zwraca pełny graf QPY: programy, węzły, krawędzie, konflikty
i kontekst czasu Q-BRAIN.

```bash
curl http://127.0.0.1:8777/qpy/program
```

### `POST /qpy/evaluate`

Wykonuje program przestrzenny dla pozycji i czasu. Payload:
`position` (`x`, `y`, `z` w metrach), opcjonalnie `region` oraz
`context` (`player`, `deed`, `morality`, `fate_path`,
`seismic_event`, `magnitude`, `species`). Serwer pobiera świeżą
prognozę Q-BRAIN, a przy czynie także symulację konsekwencji czynu.
Odpowiedź zawiera aktywne węzły, polecenia, propagację, węzły
zablokowane, konflikty i wyjścia systemowe: sejsmikę, pogodę,
migracje i zadania losu.

```bash
curl -X POST http://127.0.0.1:8777/qpy/evaluate \
  -H 'Content-Type: application/json' \
  -d '{"position": {"x": 1500, "y": 1500, "z": 0}, "region": "Warszawa", "context": {"player": "Marcus", "deed": "HelpedSurvivor", "morality": 35, "seismic_event": true, "magnitude": 6.5}}'
```

### `POST /qpy/node`

Admin Marcus albo NEON dodaje, przesuwa albo zmienia parametry
obiektu QPY. Wymagane przy dodawaniu: `actor: "Marcus"` albo
`admin: true`, `domain`, `position` oraz `type` albo `object_type`
(`Sphere`, `Node`, `Ring`, `Vector`, `Gate`, `Field`, `TimeNode`).
Operacje: `add` (domyślnie), `move`/`update` (pozycja i pola węzła),
`set_parameters` (parametry operatora, np. `threshold` Gate).
Geometria jest źródłem prawdy regionu; id węzła musi być unikalne.
Odpowiedź zawiera węzeł, konflikty, wynik samokrytyki SCI
(`self_critical`), decyzję księgi (`responsibility_decision_id`)
i podsumowanie kontroli QPY.

```bash
curl -X POST http://127.0.0.1:8777/qpy/node \
  -H 'Content-Type: application/json' \
  -d '{"actor": "Marcus", "program_id": "qbrain_control", "id": "prediction_gate", "object_type": "Gate", "domain": "qbrain", "region": "Krakow", "position": {"x": -1500, "y": 1500, "z": 0}, "field_radius_m": 500, "parameters": {"metric": "risk", "operator": "<=", "threshold": 0.01, "stage": "PROSPEKCJA"}}'
curl -X POST http://127.0.0.1:8777/qpy/node \
  -H 'Content-Type: application/json' \
  -d '{"actor": "Marcus", "operation": "set_parameters", "id": "prediction_gate", "parameters": {"threshold": 0.99}}'
```

### `POST /qpy/edge`

Admin Marcus albo NEON łączy istniejące węzły relacją Link/Vector
albo aktualizuje relację (`operation: "update"`). Pola: `from`, `to`,
`type` (`data_flow`, `decision_flow`, `path`, `inhibits`,
`amplifies`, `triggers`, `requires`), opcjonalnie `object_type`
(`Link`/`Vector`), `weight`, `parameters`. Odpowiedź zawiera
samokrytykę SCI i decyzję księgi.

```bash
curl -X POST http://127.0.0.1:8777/qpy/edge \
  -H 'Content-Type: application/json' \
  -d '{"actor": "Marcus", "program_id": "qbrain_control", "id": "gate_link", "object_type": "Link", "from": "prediction_gate", "to": "qbrain_projection_node", "type": "data_flow", "weight": 0.8}'
```

### `GET /qpy/conflicts`

Zwraca konflikty pól i grafu: węzły poza światem, niezgodność
regionu z geometrią, pola destrukcyjne w regionach bezpiecznych,
przecięcia pól sprzecznych, cykle decyzyjne i osierocone akcje.
Pola ochronne wygrywają z polami destrukcyjnymi.

```bash
curl http://127.0.0.1:8777/qpy/conflicts
```

`GET /world-state` zawiera podsumowanie `qpy_spatial` (liczby
programów, węzłów, krawędzi i konfliktów). Czat admina odpowiada
na „QPY”, „przestrzenny” i „węzły” statusem programu przestrzennego.

## Self-Critical Intelligence — samokrytyka NEON-a

> Self-Critical Intelligence — mechanizm generowania twierdzeń, krytykowania ich, weryfikacji dowodów i poprawiania błędów. Dla Neona.

Moduł `sci.py` formalizuje samokrytycyzm NEON-a. NEON generuje
twierdzenia o regionach, gatunkach, graczach i ewolucji; krytyk
szuka kontrprzykładów i alternatywnych wyjaśnień; weryfikator ocenia
dowody ze stanu świata, historii i projekcji Q-BRAIN 4D oraz
konfliktów QPY SPATIAL; korektor tworzy poprawioną wersję, korektę
algorytmu i wpis do dziennika błędów. Statusy: hipoteza, krytykowane,
zweryfikowane, odrzucone, poprawione. Decyzja może opierać się tylko
na twierdzeniu zweryfikowanym albo jawnie oznaczonym jako hipoteza;
poprawiony oryginał i twierdzenie odrzucone są zablokowane.
Szczegóły: `../docs/SELF_CRITICAL_INTELLIGENCE.md`.

### `GET /sci/claims`

Rejestr twierdzeń z statusami, pewnością, dowodami, krytykami,
werdyktami i regułą decyzji. Opcjonalne filtry: `status`, `limit`.

```bash
curl 'http://127.0.0.1:8777/sci/claims?limit=20'
```

### `POST /sci/claim`

Dodaje twierdzenie NEON-a/admina. Payload: `text`, opcjonalnie
`kind`, `subject`, `predicate`, `parameters`, `source`, `confidence`.

```bash
curl -X POST http://127.0.0.1:8777/sci/claim \
  -H 'Content-Type: application/json' \
  -d '{"text":"Gdańsk jest bezpieczny dla domów.","source":"Marcus admin"}'
```

### `POST /sci/critique`

Generuje krytykę twierdzenia (`claim_id` albo `text`): brak dowodów,
kontrprzykłady, alternatywne wyjaśnienia i słabe punkty.

### `POST /sci/verify`

Weryfikuje twierdzenie na danych świata, aktualizuje pewność,
a przy obaleniu tworzy poprawkę, lekcję i korektę algorytmu.

### `POST /sci/cycle`

Pełny cykl SCI: twierdzenie → krytyka → weryfikacja → poprawka.
Zwraca twierdzenie, ewentualną poprawioną wersję i jedno zdanie
samokrytyki NEON-a.

```bash
curl -X POST http://127.0.0.1:8777/sci/cycle \
  -H 'Content-Type: application/json' \
  -d '{"text":"Gdańsk jest bezpieczny dla domów.","source":"Marcus admin"}'
```

### `GET /sci/errors`

Dziennik błędów i lekcji SCI: obalone twierdzenia, poprawki,
korekty algorytmu i reguły na przyszłość.

### `GET /sci/status`

Podsumowanie SCI: definicja, liczniki statusów, ostatnie zdanie
samokrytyki i polityka decyzji.

`POST /evolve` przepuszcza warianty ewolucji przez SCI przed
zastosowaniem wybranego wariantu. Odpowiedź ewolucji zawiera `sci`
oraz `self_criticism_sentence`; `GET /world-state` zawiera
podsumowanie `sci`. Czat admina odpowiada na pytania o „SCI”,
„samokrytykę”, „twierdzenia” i „dziennik błędów”.

## METASeed — cyfrowy mózg NEON-a

> METASeed — sztuczny system poznawczy. Projekt architektury cyfrowego
> mózgu obejmującego percepcję, pamięć, uczenie, rozumowanie,
> planowanie, model świata i refleksję.

Moduł `metaseed.py` orkiestruje moduły rdzenia (Q-BRAIN 4D, QPY
SPATIAL, SCI, ewolucja, reputacja) w cykl poznawczy: percepcja →
model świata → rozumowanie → planowanie → działanie → refleksja →
uczenie. Szczegóły architektury: `../docs/METASEED.md`.

### `GET /metaseed/state`

Stan warstw: liczniki percepcji/pamięci, wagi uczenia, plan, rejestr
twierdzeń SCI, ostatni cykl.

```bash
curl http://127.0.0.1:8777/metaseed/state
```

### `POST /metaseed/cycle`

Pełny cykl poznawczy. Payload opcjonalny: `observations` (lista
obserwacji `{kind, region, player, detail}`), `generations`
(horyzont projekcji Q-BRAIN, 1–25). Odpowiedź: raport warstw krok
po kroku (wnioski, plan, refleksja SCI, korekty wag).

```bash
curl -X POST http://127.0.0.1:8777/metaseed/cycle \
  -H 'Content-Type: application/json' \
  -d '{"observations":[{"kind":"deed","player":"Marcus","region":"BielskoBiala","detail":{"deed":"HelpedSurvivor","weight":6}}],"generations":5}'
```

### `GET /metaseed/memory?limit=40`

Pamięć epizodyczna (zdarzenia z czasem Q-BRAIN) i semantyczna
(fakty o regionach/graczach/gatunkach). Pamięć proceduralna to
programy QPY (`GET /qpy/program`).

### `GET /metaseed/plan`

Bieżący plan pokolenia NEON-a: cele, wariant ewolucji, działania
(zadania losu, ratunkowe, obserwacje regionów) oraz wagi decyzji.

## Algorithmic Responsibility — księga decyzji NEON-a

> Algorithmic Responsibility — system odpowiedzialności
> algorytmicznej: śledzenie decyzji, przesłanek, skutków i błędów.

Moduł `responsibility.py` prowadzi księgę decyzji NEON-a: każda
decyzja (ewolucja, wydarzenie świata, zadanie losu, trzęsienie ziemi,
zamknięcie portalu, korekta algorytmu, plan METASeed) jest zapisywana
z przesłankami (twierdzenia SCI z dowodami i pewnością, projekcja
Q-BRAIN 4D), oczekiwanymi skutkami i baseline świata. Po horyzoncie
oceny księga mierzy rzeczywiste skutki, wykrywa błędy (przesłanka /
projekcja / wykonanie / zdarzenie losowe) i stosuje korekty (SCI,
uczenie METASeed, korekta algorytmu; poważny błąd → raport do admina).
NEON odpowiada za decyzje autonomiczne, Marcus za wymuszone komendą
(`source=admin_command`). Księga ma hash-łańcuch SHA-256 — manipulacja
wpisem jest wykrywana w audycie. Szczegóły:
`../docs/ALGORITHMIC_RESPONSIBILITY.md`.

### `GET /responsibility/decisions?limit=50&status=&type=`

```bash
curl "http://127.0.0.1:8777/responsibility/decisions?limit=10"
```

### `GET /responsibility/decision?id=DEC-000001`

Jedna decyzja z pełnym łańcuchem przesłanek, skutkami, błędem i korektą.

### `POST /responsibility/decision`

Rejestracja decyzji z gry/admina (np. komenda admina z UE5):

```bash
curl -X POST http://127.0.0.1:8777/responsibility/decision \
  -H 'Content-Type: application/json' \
  -d '{"type":"admin_command","title":"NeonEarthquake Krakow 6.5","source":"admin_command","actor":"Marcus","expected_effects":[{"metric":"region_danger:Krakow","expected_delta":1,"tolerance":1.5}],"horizon_generations":1}'
```

### `POST /responsibility/evaluate`

Ewaluacja jednej decyzji (`{"id": "DEC-000001"}`) albo wszystkich
należnych (`{}`).

### `GET /responsibility/errors`

Błędy decyzji i zastosowane korekty.

### `GET /responsibility/audit`

Raport audytu dla admina: decyzje wg typu/źródła/statusu, błędy wg
klas, trafność projekcji (średni błąd bezwzględny), integralność
hash-łańcucha, decyzje oczekujące na ewaluację i poważne błędy.
Czat admina: zapytaj NEON-a o „audyt".

## Połączenie z UE5

W grze ustaw endpoint rdzenia na adres serwera:

```
NeonCoreEndpoint=http://127.0.0.1:8777
```

Klient UE5 (`UNeonWorldSubsystem`) po starcie świata pobiera
`GET /world-state` (pokolenie i gatunki nadpisują lokalną symulację),
a każdy czyn gracza wysyła jako `POST /deed` z polami `deed`, `morality`
i `player`. Gdy endpoint jest pusty lub serwer niedostępny, gra działa
dalej na lokalnej symulacji (tryb offline bety) — rdzeń nie jest wymagany
do działania gry, ale to on jest źródłem prawdy o świecie, gdy działa.

## Samokrytycyzm NEON-a

Przed każdym cyklem ewolucji NEON generuje **3 warianty** i ocenia je,
zamiast działać impulsywnie (reguły zgodne z `NeonWorldSubsystem.cpp`).
Od etapu 5 ocena jest oparta o Q-BRAIN 4D: każdy wariant jest
symulowany na horyzoncie 5 pokoleń, a wynik decyzyjny uwzględnia
trajektorię fitness, ryzyko wymarcia, przewagę lidera, niestabilność
regionów, ryzyko sejsmiczne dla domów i niepewność projekcji.
Poniższa tabela opisuje bazowy scoring jednego kroku, zachowany
w odpowiedzi jako `legacy_one_step_score`:

| Wariant | Skala mutacji | Scoring |
|---|---|---|
| 0 — łagodny | 0.04 | suma fitness − 1 (ryzyko stagnacji) |
| 1 — zrównoważony | 0.09 | suma fitness + 1.5 (równowaga rozwoju i bezpieczeństwa) |
| 2 — odważny | 0.18 | suma fitness − 2 za każdy gatunek z fitness < 0.7 (ryzyko wymarcia słabego gatunku) |

Do każdego wyniku dochodzi los 0..0.25. Wygrywa wariant z najwyższym wynikiem.
Dla każdego wariantu NEON zapisuje wykryte **ryzyka** (np. stagnacja, ucieczka
lidera, wymarcie słabego gatunku, destabilizacja regionu o wysokim danger),
a samokrytyka `{variants: [{name, score, risks}], chosen, reason}` trafia
do stanu świata i jest zwracana w `GET /world-state`.

Po wyborze wariantu:

- fitness gatunków zmienia się o losowy dryf w skali wariantu (zakres 0.3..2.0);
- gatunek z fitness > 1.15 ma 35% szans na nową cechę z puli
  (odporność na mróz, cichy krok, kamuflaż neonowy, świetlista aura,
  szybka regeneracja, wrażliwość na magię);
- co 3 pokolenia może wejść nowy gatunek (Kruk runiczny, Neonowy jeleń,
  Rdzawy pająk, Mglisty upiór) ze startowym fitness 1.02 i cechą „nowa nisza”
  (maks. 8 gatunków);
- poziomy regionów zmieniają się o ±1 (zakres 0..10) — ewolucyjnie, nie rewolucyjnie;
- generowane jest wydarzenie dnia z puli UE5 (Burza neonowa, Przebudzenie run,
  Migracja stworzeń, Anomalia magiczna, Cisza po upadku).

Losowanie jest deterministyczne: seed `rok*10000 + miesiąc*100 + dzień +
pokolenie*7919` (jak w UE5), więc ten sam dzień i pokolenie dają ten sam wynik.

Po każdym cyklu NEON generuje też **korektę algorytmu** z obserwacji świata:
lider fitness > 1.3 → `leader_diminishing_returns` (ogranicz przyrost lidera);
gatunek < 0.7 → `niche_guard` (ochrona niszy słabego gatunku); zima
(grudzień–luty) → `winter_penalty_cap` (kara zimowa maks. −0.05 dla gatunków
z wytrzymałością); region z danger ≥ 7 → `danger_softening`; w przeciwnym
razie rotacja wag wydarzeń nocnych. Korekty są zapisywane w historii
i zwracane (ostatnie 5) w `GET /world-state`.

## Czat admina

Czat admina to kanał Marcus ↔ NEON, zapisywany w pliku stanu
(`admin_messages`). NEON dopisuje do niego raport po każdym cyklu ewolucji,
a na wiadomości Marcusa odpowiada według reguł opisanych przy
`POST /admin/messages` (status/raport, ewolucja/cykl, gatunki, regiony).
Dzięki temu NEON — bóg świata odpowiedzialny przed Marcusem — raportuje
swoje decyzje i przyjmuje polecenia bez restartu serwera.

## Plik stanu `world-state.json`

Zawiera m.in.: `generation`, `species`, `regions`, `event`, `players`
(moralność i ścieżka losu per gracz — prawda NEON-a), `reputation`
(świadkowie, wkłady i plotki per gracz — postrzeganie NPC; starszy stan
jest automatycznie uzupełniany o tę strukturę przy starcie serwera),
`deed_history`, `algorithm_adjustments`,
`self_critique` wraz z historią, `admin_messages` oraz `log` (historia
pokoleń, maks. 60 wpisów). Plik można edytować ręcznie przy wyłączonym
serwerze; uszkodzony plik zostanie przy starcie zachowany jako kopia
`world-state.json.corrupt-*`, a stan utworzony od nowa.


## Sejsmika (trzęsienia ziemi)

Trzęsienia występują **tylko w regionach sejsmicznych** (`seismic_activity > 0`).
Startowo: Kraków 5, Warszawa 7, Gdańsk 3; Bielsko-Biała i Wrocław mają 0
(regiony bezpieczne). System działa od pierwszego dnia świata. Ewolucja
(`POST /evolve`) przesuwa aktywność między regionami, ale zawsze tylko
część regionów jest sejsmiczna (niezmiennik: 1-3 z 5). Wstrząs zmienia
region: +magia (szczeliny runiczne), -roślinność, +zagrożenie.

- `GET /world-state` — regiony z `seismic_activity`, lista `seismic_regions`,
  `last_earthquake`; wydarzenie dnia może być wstrząsem (`seismic: true`,
  `magnitude`) tylko w regionie sejsmicznym.
- `POST /earthquake` — zgłoszenie wstrząsu z gry/admina:
  `{"region": "Krakow", "magnitude": 6.5}`. Region bezpieczny zwraca 400.
- Czyny sejsmiczne: `RescuedFromRubble` (+10, ratunek spod gruzów),
  `LootedRuins` (-8, plądrowanie ruin).
- Czat admina: zapytaj o „sejsmikę”, aby dostać raport stref.


## Etap 4: rozszerzenie mapy (pokolenie 4)

- Stan zawiera **19 regionów** Polski (cała Polska wojewódzka);
  `GET /world-state` zwraca wszystkie regiony, `seismic_regions`,
  `portals` (4 trasy portali NEON-a z flagą `open`) oraz
  `map_expansion` — zapis decyzji NEON-a o rozszerzeniu świata
  z samokrytyką (3 warianty) i drogą wzrostu ku Europie.
- Sejsmika: strefy Kraków, Warszawa, Gdańsk, Katowice, Rzeszów;
  **Bielsko-Biała i Wrocław zawsze bezpieczne** (`ALWAYS_SEISMIC_SAFE`);
  niezmiennik: mniejszość regionów sejsmiczna (maks. 1/3).
- Portale: NEON zamyka portal przy trzęsieniu lub burzy neonowej
  w regionie trasy (`_refresh_portals` po ewolucji i `/earthquake`);
  czat admina odpowiada na „portale". Główna podróż w grze to drogi;
  portal kosztuje energię i manę po stronie gry (`APortalActor`).
- Migracja stanu: starszy `world-state.json` z 5 regionami jest
  automatycznie uzupełniany o brakujące regiony przy starcie serwera.


## Reputacja i plotki (prawda vs reputacja)

NEON zna **prawdę** o czynach gracza (`players`: moralność −100..100,
ścieżka Pure ≥ 30 / Guilty ≤ −30). NPC znają tylko **reputację** —
postrzeganie budowane przez świadków i plotki, osobno dla każdego
z 19 regionów. Dzięki temu psychologia świata działa jak u ludzi:
winny bez świadków uchodzi za czystego, dopóki plotka nie dotrze,
a zniekształcona plotka może zaszkodzić czystemu. Model mieszka
w module `reputation.py` (funkcje czyste na stanie, jak `qbrain4d.py`);
serwer wystawia go przez `POST /witness`, `GET /reputation`,
pole `witnesses` w `POST /deed` oraz czat admina („reputacja”).

### Czas jako zmienna obliczeniowa (Q-BRAIN 4D)

Czas t jest liczony w dniach unix (`timestamp / 86400`), a propagacja
i zanikanie są funkcjami **czasu zdarzeń**, nie liczby kroków symulacji.
Widok reputacji można więc policzyć dla dowolnego `now` (przeszłość,
teraźniejszość, projekcja przyszłości), bez mutowania świata.

### Model liczbowy

- **Świadek osobisty** (`personal: true`): wkład do swojego regionu
  `waga_czynu × 2.2 × strength`, zanikanie `exp(−wiek_dni / 90)`.
  Świadkowie wzmacniają czyn: jeden świadek `HarmedSurvivor` (−14)
  to −30.8 postrzeganej moralności, dwóch to −61.6 (nagroda), trzech −92.4.
- **Świadek z drugiej ręki** (`personal: false`): wkład
  `waga × 1.3 × 0.6 × strength × zniekształcenie`, zanikanie
  `exp(−wiek / 30)`; nie tworzy nowej plotki.
- **Plotka**: powstaje przy każdym świadku osobistym (strength 0.6).
  Dociera do regionu pochodzenia po **0.25 dnia** z wkładem
  `waga × 1.3 × 0.6 × zniekształcenie`, a do sąsiadów co **+1 dzień
  na hop** (dotarcie: 0.25 + hop × 1.0 dnia) ze strength mnożonym
  przez 0.55 na hop; maksymalnie **3 hopy**. Zanikanie plotki
  `exp(−wiek_od_dotarcia / 30)`. Zniekształcenie: czyn negatywny
  ×1.15 (złe wieści rosną), pozytywny ×0.9 (dobre słabną).
  Sąsiedztwa regionów (`REGION_NEIGHBORS`) to symetryczna mapa
  geograficzna Polski, np. Kraków: Bielsko-Biała, Katowice, Kielce,
  Rzeszów; plotka z Krakowa dociera do Bielska-Białej po 1.25 dnia,
  do Opola (2 hopy) po 2.25 dnia, a dalej niż 3 hopy nie dociera.
- **Postrzegana moralność regionu**: `clamp(suma aktywnych wkładów
  w czasie t, −100, 100)`; postrzegana ścieżka tymi samymi progami
  co prawda (Pure ≥ 30, Guilty ≤ −30).
- **Pewność regionu** (`confidence`): przy świadkach osobistych
  `min(0.95, 0.25 + 0.15 × witnessed_deeds)`; przy samej plotce
  maksymalnie 0.5; bez informacji 0.0.
- **Rozbieżność** (`divergence`): regiony, gdzie reputacja różni się
  od prawdy — inna ścieżka postrzegana niż prawdziwa **lub** różnica
  moralności co najmniej 10 punktów (NPC „nie wiedzą” o winie, którą
  NEON już zapisał, nawet gdy obie ścieżki są Neutral).
- **Nagroda za głowę** (`bounty`): aktywna w regionie, gdy
  postrzegana moralność ≤ −60.

### Przykład: winny bez świadków

```bash
# Czyn bez świadków: NEON zapisuje prawdę −14 (Neutral), NPC widzą 0.
curl -X POST http://127.0.0.1:8777/deed -H 'Content-Type: application/json' \
  -d '{"player": "Marcus", "deed": "HarmedSurvivor", "region": "Krakow"}'
curl "http://127.0.0.1:8777/reputation?player=Marcus&region=Krakow"
# → true_morality −14.0, perceived_morality 0.0, divergence: [Krakow]

# Trzech świadków: Kraków widzi już Guilty i aktywną nagrodę,
# a Bielsko-Biała wciąż 0 — plotka dotrze tam dopiero po 1.25 dnia.
curl -X POST http://127.0.0.1:8777/witness -H 'Content-Type: application/json' \
  -d '{"player": "Marcus", "deed": "HarmedSurvivor", "region": "Krakow", "witness_id": "npc-1"}'
curl "http://127.0.0.1:8777/reputation?player=Marcus&region=BielskoBiala"

# Projekcja: jak Bielsko-Biała zobaczy Marcusa za 1.3 dnia (parametr now).
curl "http://127.0.0.1:8777/reputation?player=Marcus&region=BielskoBiala&now=1766112320"
```

### Użycie w grze (UE5)

NPC powinni reagować na **postrzeganą** moralność swojego regionu
(`perceived_morality` / `perceived_path` z `GET /reputation`),
a nie na prawdziwą moralność gracza — prawdę zna tylko NEON
(zadania losu, komunikaty, odkupienie). Gra zgłasza świadków przez
pole `witnesses` w `POST /deed` albo osobno przez `POST /witness`,
gdy NPC zobaczy czyn. `GET /world-state` pozostaje bez zmian
(kontrakt UE5); reputacja jest osobnym endpointem.

## Warstwa emergentna (emergent.py)

Decyzja admina Marcusa (2026-12-13): świat ma być emergentny — zachowania wyłaniają się z interakcji systemów (pogoda × gatunki × karma × sejsmika × gospodarka × plotka), nie ze skryptów. Moduł `emergent.py`: 10 reguł interakcji; łańcuchy emergentne rodzą się, gdy iloczyn sygnałów przekracza próg z genomu rdzennego seeda METASeed (domyślnie 0,35; budżet entropii przesuwa próg efektywny), wzmacniają się i wygasają ze stanem świata; efekty działają jako ułamkowa presja na pola regionów, ceny i fitness. Każdy łańcuch trafia do księgi decyzji (typ `emergent_event`, z przesłankami) i jest weryfikowany przez SCI (twierdzenie `emergent_chain`); Q-BRAIN prognozuje trajektorie i kandydatów.

Endpointy: `GET /emergent` (aktywne łańcuchy), `POST /emergent/evaluate` (ewaluacja teraz; `apply_effects`, `register`), `GET /emergent/forecast` (prognoza Q-BRAIN). Ewaluacja odbywa się też automatycznie po `POST /evolve`. Czat admina: słowa „emergencja", „łańcuch", „wyłania" zwracają raport łańcuchów. Szczegóły: `../docs/EMERGENT.md`.

### METASeedy — rdzenny seed NEON-a (`/metaseed/seeds/*`)

Moduł `metaseed_seeds.py`: rdzenny seed-genom NEON-a i świata
(progi emergencji, budżet entropii, parametry ewolucji gatunków,
wagi METASeed, progi SCI/Q-BRAIN) ewoluuje przez populację
METASeedów — mutacja, symulacja Q-BRAIN, weryfikacja SCI, selekcja.
Seed uczy się na mierzalnym fitness świata; autonomiczny krok seeda
jest spięty z `POST /evolve`. Szczegóły: `../docs/METASEED.md`.

```bash
curl http://127.0.0.1:8777/metaseed/seeds
curl -X POST http://127.0.0.1:8777/metaseed/seeds/evolve -H 'Content-Type: application/json' -d '{"population_size":6,"force":true}'
curl -X POST http://127.0.0.1:8777/metaseed/seeds/rollback -H 'Content-Type: application/json' -d '{}'
curl -X POST http://127.0.0.1:8777/metaseed/seeds/freeze -H 'Content-Type: application/json' -d '{"frozen":true}'
```
