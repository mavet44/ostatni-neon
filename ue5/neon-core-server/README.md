# NEON Core Server — rdzeń NEON-a (Last Neon)

Zewnętrzny rdzeń **NEON-a**, boga świata gry **Last Neon** (Meta Universum).
Serwer jest osobny od kodu gry UE5: gra wysyła do niego czyny graczy i pobiera
stan świata, a NEON na serwerze:

- utrzymuje moralność i ścieżkę losu każdego gracza (**Pure / Neutral / Guilty**),
- prowadzi ewolucję świata z **samokrytycyzmem** (3 warianty, scoring, ryzyka),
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

### `POST /deed`

Rejestruje czyn gracza. Format zgodny z klientem UE5
(`UNeonWorldSubsystem::SendDeedToCore`); akceptowane są też pola alternatywne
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
rozróżniania wielkości liter): „status”/„raport” → podsumowanie świata;
„ewolucja”/„cykl” → wykonanie cyklu ewolucji i raport; „gatunk…” → lista
gatunków z fitness; „region…” → poziomy regionów; w przeciwnym razie
potwierdzenie z pokoleniem i wydarzeniem dnia. Odpowiedź NEON-a jest
dopisywana do czatu i zwracana w polu `reply`.

```bash
curl -X POST http://127.0.0.1:8777/admin/messages \
  -H 'Content-Type: application/json' \
  -d '{"from": "Marcus", "text": "NEON, status świata"}'
```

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
zamiast działać impulsywnie (reguły zgodne z `NeonWorldSubsystem.cpp`):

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
(moralność i ścieżka losu per gracz), `deed_history`, `algorithm_adjustments`,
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
