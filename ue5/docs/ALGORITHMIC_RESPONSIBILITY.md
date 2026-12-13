# Algorithmic Responsibility — odpowiedzialność algorytmiczna NEON-a

Definicja Wiktora: „Algorithmic Responsibility — system
odpowiedzialności algorytmicznej: śledzenie decyzji, przesłanek,
skutków i błędów."

## Zasada

NEON jest bogiem świata Last Neon, ale nie jest nieomylny. Każda
decyzja NEON-a — i każda decyzja wymuszona przez admina Marcusa —
trafia do **księgi decyzji** (decision ledger) wraz z przesłankami,
oczekiwanymi skutkami, rzeczywistymi skutkami mierzonymi po czasie,
błędami i korektami. Admin może audytować każdą decyzję i cały jej
łańcuch przesłanek.

## Co jest decyzją

Do księgi trafiają automatycznie:

- **ewolucja** (`evolution`) — wybór wariantu ewolucji pokolenia,
- **wydarzenie świata** (`world_event`) — wydarzenie dnia,
- **zadanie losu** (`fate_quest`) — przypisanie zadania losu graczowi
  po jego czynie,
- **trzęsienie ziemi** (`earthquake`) — wstrząs autonomiczny NEON-a
  albo wymuszony komendą admina (`NeonEarthquake`),
- **zamknięcie portalu** (`portal_closure`) — NEON zamyka portal przy
  wstrząsie lub burzy neonowej,
- **korekta algorytmu** (`algorithm_correction`),
- **plan METASeed** (`metaseed_plan`) — plan cyklu poznawczego,
- **decyzje zgłoszone przez grę** (`game_report`, `admin_command`)
  przez `POST /responsibility/decision`.

## Wpis księgi

Każdy wpis zawiera:

- `id` (np. `DEC-000007`), numer sekwencji, czas, pokolenie świata,
- typ, źródło i aktora decyzji oraz pole `responsible` (kto ponosi
  odpowiedzialność),
- **przesłanki** (`premises`): twierdzenia Self-Critical Intelligence
  z dowodami i pewnością (z `sci_claim_id` do rejestru SCI), projekcję
  Q-BRAIN 4D oraz odniesienia do danych świata (`data_refs`),
- **oczekiwane skutki** (`expected_effects`): metryki świata
  (`species_fitness:<gatunek>`, `region_<pole>:<region>`,
  `player_morality:<gracz>`, `player_fate_path:<gracz>`,
  `portal_open:<portal>`, `event_title:world`, …) z oczekiwaną deltą
  albo wartością docelową i tolerancją,
- **baseline** — migawkę metryk świata z chwili decyzji,
- **horyzont oceny** (`evaluate_at_generation`) — pokolenie, w którym
  skutki zostaną zmierzone,
- po ewaluacji: **rzeczywiste skutki** (`actual_effects`), wynik
  ewaluacji, ewentualny **błąd** i **korektę**,
- `prev_hash` i `entry_hash` — hash-łańcuch SHA-256 księgi.

## Odpowiedzialność

- `source = neon_autonomous` — NEON odpowiada za decyzje autonomiczne.
- `source = admin_command` — Marcus odpowiada za decyzje wymuszone
  komendą (np. `NeonEarthquake Krakow 6.5`); księga oznacza je polem
  `responsible: "Marcus (admin)"`. Nawet admin nie omija reguły stref
  sejsmicznych — wstrząs w regionie bezpiecznym jest odrzucany przed
  rejestracją decyzji.
- `source = game_report` — zgłoszenia z rozgrywki (gra jako świadek
  decyzji, np. lokalna decyzja offline).

## Ewaluacja skutków i błędy

Po upływie horyzontu (albo od razu dla horyzontu 0) księga mierzy
rzeczywiste skutki: porównuje metryki baseline z bieżącym stanem
świata i sprawdza, czy delty mieszczą się w tolerancji. Rozjazd
oczekiwane/rzeczywiste jest błędem, klasyfikowanym jako:

- **błąd przesłanki** (`premise_error`) — decyzja opierała się na
  hipotezie lub twierdzeniu SCI o niskiej pewności,
- **błąd projekcji** (`projection_error`) — projekcja Q-BRAIN 4D
  rozjechała się z rzeczywistą trajektorią świata,
- **błąd wykonania** (`execution_error`) — decyzja nie odzwierciedliła
  się w stanie świata (niezgodność wartości docelowej),
- **zdarzenie losowe** (`random_event`) — skutki zmieniło późniejsze
  zdarzenie (np. wstrząs), którego decyzja nie obejmowała.

Severity błędu (low/medium/high) zależy od wielkości rozjazdu
i liczby rozjechanych metryk. Księga liczy też **trafność projekcji**:
średni błąd bezwzględny delt metryk (mean absolute error) ze wszystkich
ewaluacji — to miara jakości przewidywań Q-BRAIN 4D w czasie.

## Korekty

Po wykryciu błędu księga stosuje korektę:

1. **SCI** — pewność twierdzeń-przesłanek zostaje obniżona, twierdzenia
   w rejestrze SCI dostają status „poprawione", a błąd trafia do
   dziennika błędów SCI z lekcją.
2. **Uczenie METASeed** — wagi decyzji są korygowane (np. błąd
   projekcji obniża `evolution_boldness`, błąd sejsmiczny podnosi
   `seismic_caution`), a lekcja trafia do dziennika błędów METASeed.
3. **Korekta algorytmu** — wpis `responsibility_correction_<klasa>`
   w rejestrze korekt algorytmu NEON-a z uzasadnieniem.
4. **Poważny błąd** (severity high) — NEON raportuje go Marcusowi
   na czacie admina wraz z zastosowaną korektą.

## Integralność księgi

Księga jest append-only z hash-łańcuchem SHA-256: każdy wpis zawiera
hash poprzedniego wpisu i własny hash z kanonicznej postaci JSON.
Modyfikacja historycznego wpisu łamie łańcuch — `verify_chain()`
i audyt wykrywają ją i wskazują numer wpisu. Ewaluacja wpisu
przelicza hashe od tego wpisu dalej, więc łańcuch pozostaje spójny,
a historia ewaluacji jest częścią wpisu.

## API rdzenia NEON-a

- `GET /responsibility/decisions?limit=50&status=&type=` — księga decyzji
- `GET /responsibility/decision?id=DEC-000001` — jedna decyzja
  z pełnym łańcuchem przesłanek
- `POST /responsibility/decision` — rejestracja decyzji z gry/admina
- `POST /responsibility/evaluate` — ewaluacja jednej decyzji (`{id}`)
  albo wszystkich należnych (`{}`)
- `GET /responsibility/errors` — błędy i korekty
- `GET /responsibility/audit` — raport audytu: decyzje wg typu/źródła/
  statusu, błędy wg klas, trafność projekcji, integralność łańcucha,
  decyzje oczekujące na ewaluację, poważne błędy

Czat admina: zapytaj NEON-a o „audyt" albo „księgę decyzji".

## UE5

- `UResponsibilitySubsystem` — klient księgi w grze (HTTP do rdzenia,
  fallback offline: lokalna księga z hash-łańcuchem), rejestracja
  decyzji z gry (zamknięcia portali, zadania losu, komendy admina).
- `UResponsibilityWidget` — panel admina Marcusa: lista decyzji,
  przesłanki, oczekiwane vs rzeczywiste skutki, błędy, korekty i audyt.

## Granice uczciwości

Algorithmic Responsibility śledzi decyzje systemu gry i ich mierzalne
skutki w danych świata. „Odpowiedzialność" oznacza tu jawny,
audytowalny zapis przesłanek, skutków i korekt — nie podmiotowość
prawną ani świadomość NEON-a. Metryki skutków są przybliżeniem:
świat zmieniają też gracze i zdarzenia losowe, dlatego księga
rozróżnia błąd NEON-a od zdarzenia losowego i raportuje niepewność
adminowi zamiast udawać pewność.
