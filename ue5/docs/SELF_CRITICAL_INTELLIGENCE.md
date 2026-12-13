# Self-Critical Intelligence (SCI) — NEON

## Definicja

> „Self-Critical Intelligence — mechanizm generowania twierdzeń, krytykowania ich, weryfikacji dowodów i poprawiania błędów. Dla Neona.”

Self-Critical Intelligence formalizuje samokrytycyzm NEON-a. Wcześniej NEON
porównywał trzy warianty ewolucji i odrzucał ryzykowne; SCI zamienia ten
nawyk w jawny, audytowalny cykl poznawczy dla każdego ważnego twierdzenia
o świecie.

SCI nie jest twierdzeniem o świadomości ani AGI. To jawna procedura
obliczeniowa NEON-a: twierdzenia są zapisywane, krytykowane, sprawdzane
na danych świata i poprawiane, gdy dowody im przeczą.

## Cykl SCI

### 1. Generowanie twierdzeń

NEON formułuje twierdzenia o świecie, na przykład:

- „Wilki migrują na zachód.”
- „Kraków jest niebezpieczny dla domów.”
- „Gracz Marcus jest czysty.”
- „Wariant zrównoważony jest najlepszym wyborem ewolucji pokolenia 5.”
- „Gdańsk jest bezpieczny dla domów.”

Generator twierdzeń działa na danych świata: regionach, gatunkach, czynach
graczy, sejsmice, wydarzeniach, historii Q-BRAIN 4D i decyzjach ewolucyjnych.
Admin Marcus albo NEON może też dodać twierdzenie ręcznie przez API.

Każde twierdzenie ma:

- treść,
- rodzaj i podmiot (region, gatunek, gracz, wariant ewolucji albo świat),
- predykat możliwy do sprawdzenia,
- źródło,
- czas i pokolenie,
- status: hipoteza, krytykowane, zweryfikowane, odrzucone albo poprawione,
- pewność 0..1,
- dowody za, przeciw i neutralne,
- krytyki,
- wynik weryfikacji,
- poprawkę, jeśli twierdzenie było błędne,
- regułę użycia w decyzji.

### 2. Krytykowanie twierdzeń

Krytyk SCI atakuje twierdzenie, zanim NEON użyje go do decyzji. Krytyka
szuka:

- kontrprzykładów w stanie świata,
- alternatywnych wyjaśnień,
- braku danych albo zbyt krótkiej historii,
- sprzeczności z historią Q-BRAIN 4D,
- nadmiernego uogólnienia poza region, gatunek, gracza lub pokolenie,
- bliskości progu decyzyjnego (np. moralność blisko granicy ścieżki losu),
- konfliktu między jednorazowym scoringiem a projekcją wielopokoleniową,
- błędów regułowych w programie QPY SPATIAL.

Krytyka obniża pewność twierdzenia i ustawia status „krytykowane”.
Twierdzenie po krytyce nie jest jeszcze decyzją.

### 3. Weryfikacja dowodów

Weryfikator SCI sprawdza twierdzenie na dowodach:

- bieżący stan świata: regiony, gatunki, gracze, wydarzenia, sejsmika,
- historia czynów i moralności graczy,
- oś czasu Q-BRAIN 4D: snapshoty wcześniejszych stanów,
- projekcje Q-BRAIN 4D: warianty ewolucji na kilka pokoleń,
- prognozy Q-BRAIN 4D: ryzyko sejsmiczne, migracje, trendy regionów,
- symulacje konsekwencji czynów Q-BRAIN 4D,
- reguły i konflikty QPY SPATIAL: pola, węzły, cykle decyzyjne i pola ochronne.

Każdy dowód ma kierunek (za/przeciw/neutralny), źródło, opis i siłę 0..1.
Wynik weryfikacji może być:

- `supported` — twierdzenie wsparte dowodami,
- `partially_supported` — twierdzenie częściowo wsparte, zwykle z ograniczeniem pewności,
- `refuted` — twierdzenie obalone dowodami,
- `inconclusive` — za mało dowodów, by uczciwie rozstrzygnąć.

### 4. Poprawianie błędów

Gdy dowody obalają twierdzenie, korektor SCI:

- tworzy poprawioną wersję twierdzenia,
- oznacza oryginał jako poprawiony albo odrzucony,
- zapisuje błąd w dzienniku błędów,
- zapisuje lekcję dla przyszłych decyzji,
- dodaje korektę algorytmu, gdy błąd wynika z reguły decyzyjnej,
- blokuje użycie błędnego oryginału w decyzjach.

Przykład: twierdzenie „Gdańsk jest bezpieczny dla domów” zostaje obalone,
bo Gdańsk ma aktywność sejsmiczną większą od zera. Poprawka brzmi:
„Gdańsk nie jest w pełni bezpieczny dla domów: aktywność sejsmiczna oznacza
ryzyko wstrząsów; domy wymagają wzmocnień antysejsmicznych i napraw, a pełne
bezpieczeństwo sejsmiczne dają regiony z sejsmiką 0.” Korekta algorytmu:
twierdzenia o pełnym bezpieczeństwie domów wymagają `seismic_activity=0`.

## Pewność twierdzeń

Pewność SCI nie jest pewnością absolutną. To miara tego, jak mocno dowody
wspierają twierdzenie po krytyce.

Orientacyjne poziomy:

- 0.05–0.25: twierdzenie obalone albo bardzo słabe,
- 0.26–0.45: hipoteza słaba lub nierozstrzygnięta,
- 0.46–0.65: twierdzenie częściowo wsparte,
- 0.66–0.85: twierdzenie zweryfikowane w granicach modelu,
- 0.86–0.95: twierdzenie silnie wsparte bieżącymi danymi świata.

NEON nie powinien ukrywać niepewności. Raport do admina ma zawierać jedno
zdanie samokrytyki, na przykład:

> Samokrytyka: twierdzenie przetrwało krytykę i weryfikację, ale jego pewność ograniczam, bo projekcje Q-BRAIN mają granice.

albo:

> Samokrytyka: myliłem się w twierdzeniu o bezpieczeństwie Gdańska; dowody zmuszają mnie do poprawki.

## Twierdzenia a decyzje

Zasada decyzyjna SCI:

- decyzje świata mogą opierać się na twierdzeniach zweryfikowanych,
- hipotezy mogą być użyte tylko jawnie jako hipotezy, z oznaczoną niepewnością,
- twierdzenia odrzucone i poprawione oryginały nie mogą sterować decyzją,
- poprawiona wersja twierdzenia może sterować decyzją po weryfikacji,
- decyzja ewolucyjna musi przejść cykl SCI: twierdzenie o optymalności
  wariantu jest krytykowane i weryfikowane projekcją Q-BRAIN przed zastosowaniem.

W ewolucji NEON tworzy twierdzenia dla wariantów łagodnego, zrównoważonego
i odważnego. Wariant wybrany przez Q-BRAIN zostaje zweryfikowany; twierdzenia
o optymalności pozostałych wariantów są odrzucane lub poprawiane. Jeśli
jednokrokowy scoring wskazuje inny wariant niż projekcja Q-BRAIN, SCI zapisuje
korektę algorytmu: jednorazowy scoring nie może nadpisywać projekcji
zweryfikowanej przez SCI.

## Integracja z Q-BRAIN 4D

Q-BRAIN 4D dostarcza SCI czasu jako zmiennej obliczeniowej:

- historia stanów świata pozwala sprawdzać trendy,
- projekcje wariantów pozwalają krytykować decyzje przed ich skutkami,
- prognozy sejsmiczne i migracyjne są dowodami, ale nie gwarancjami,
- symulacja czynu pozwala ocenić konsekwencje moralne przed reakcją NEON-a.

SCI traktuje projekcję jako dowód scenariuszowy, nie jako fakt. Dlatego
twierdzenia oparte wyłącznie o projekcję mają ograniczoną pewność.

## Integracja z QPY SPATIAL

QPY SPATIAL dostarcza SCI dowodów regułowych:

- konflikty pól programu przestrzennego obniżają zaufanie do twierdzeń regułowych,
- brak błędów regułowych wspiera twierdzenie tylko słabo,
- pola ochronne i reguły bezpieczeństwa są dowodem przeciw twierdzeniom,
  które próbowałyby ominąć niezmienniki świata (np. sejsmika w regionach bezpiecznych).

## Integracja z METASeed

METASeed używa SCI jako warstwy refleksji. Wnioski rozumowania i plan
poznawczy przechodzą przez rejestr SCI: METASeed otrzymuje liczby twierdzeń
zweryfikowanych, poprawionych i pozostawionych jako hipotezy oraz zdanie
samokrytyki. Uczenie METASeed może wtedy zwiększać ostrożność po poprawkach.

## Integracja z Algorithmic Responsibility

Decyzje ewolucyjne NEON-a trafiają do księgi odpowiedzialności z przesłankami
SCI: identyfikatorami twierdzeń, statusami, pewnością, dowodami i poprawkami.
Dzięki temu admin Marcus może audytować nie tylko decyzję, ale też to,
na jakich twierdzeniach NEON ją oparł i które twierdzenia zostały obalone.

## API rdzenia NEON-a

- `GET /sci/claims` — rejestr twierdzeń; parametry `status`, `kind`, `limit`.
- `POST /sci/claim` — dodaj twierdzenie; opcjonalnie `run_cycle: true`.
- `POST /sci/critique` — krytykuj twierdzenie po `claim_id` albo treści.
- `POST /sci/verify` — zweryfikuj twierdzenie po `claim_id` albo treści.
- `POST /sci/cycle` — pełny cykl: twierdzenie, krytyka, weryfikacja, poprawka.
- `GET /sci/errors` — dziennik błędów i lekcji.
- `GET /sci/status` — podsumowanie SCI i ostatnie zdanie samokrytyki.

Przykład pełnego cyklu:

```bash
curl -X POST http://127.0.0.1:8777/sci/cycle \
  -H 'Content-Type: application/json' \
  -d '{"text":"Gdańsk jest bezpieczny dla domów."}'
```

## UE5

W UE5 SCI jest widoczne dla admina Marcusa jako panel twierdzeń NEON-a:
statusy, pewność, dowody, krytyki, poprawki i dziennik błędów. Raporty
NEON-a zawierają jedno zdanie samokrytyki z cyklu SCI. Panel nie zastępuje
rdzenia NEON-a; jest oknem admina na rejestr twierdzeń rdzenia.

## Granice uczciwości

- SCI nie dowodzi, że NEON jest świadomy.
- SCI nie zamienia projekcji Q-BRAIN w pewną przyszłość.
- SCI nie ukrywa błędów: obalone twierdzenia zostają w rejestrze jako poprawione lub odrzucone.
- SCI nie pozwala nazywać hipotezy wiedzą.
- SCI ma przyznawać adminowi niepewność, gdy dane świata są za słabe.
