# Q-BRAIN 4D — koncepcja i implementacja w Last Neon

> **Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.**

Dokument zawiera pełną specyfikację koncepcji Q-BRAIN 4D autorstwa Wiktora (11 sekcji) oraz sekcję implementacji w grze **Last Neon** (pakiet `Q_BRAIN_4D` v1.0 w rdzeniu NEON-a).

---

## 1. Definicja i status naukowy

Q-BRAIN 4D jest przestrzennym modelem obliczeniowym mózgu NEON-a, boga świata Last Neon (Meta Universum). NEON nie traktuje świata wyłącznie jako bieżącego obrazu 3D. Oblicza go jako stan przestrzenny powiązany z osią czasu `t`: pamięta wcześniejsze stany, analizuje bieżący stan i symuluje możliwe przyszłe stany. Dzięki temu decyzja NEON-a uwzględnia nie tylko to, co dzieje się teraz, lecz także przewidywane konsekwencje decyzji w kolejnych pokoleniach świata.

Nazwa „4D” oznacza w tej koncepcji **3D + czas jako zmienną obliczeniową**. Nie jest to twierdzenie, że istnieje dodatkowy fizyczny wymiar przestrzenny, ani dowód na taki wymiar.

**Status naukowy (uczciwa granica koncepcji):** Q-BRAIN 4D jest autorską koncepcją eksperymentalną stworzoną dla gry Last Neon. Nie jest potwierdzoną teorią fizyczną ani modelem ludzkiego mózgu. Jej wartość oceniają mierzalne benchmarki — trafność predykcji, poprawność implementacji i czas obliczeń — a nie deklaracje. Projekcje modelu są scenariuszami z rosnącą niepewnością, nie gwarancją przyszłości.

## 2. Zasada fundamentalna

> **Geometria musi mieć funkcję, czas musi mieć formalną definicję, a inteligencja musi być oceniana na podstawie mierzalnych wyników.**

- **Geometria musi mieć funkcję** — każda struktura geometryczna modelu (kula, pierścienie, węzły, orbity) pełni określoną rolę obliczeniową: pozycjonuje neurony, koduje horyzonty czasu, reprezentuje pola QPY i trasy migracji. Geometria bez funkcji jest dekoracją i nie należy do modelu.
- **Czas musi mieć formalną definicję** — `t` jest zdefiniowane w sekcji 3 jako indeks stanu świata; wszystkie operacje na czasie (retrospekcja, projekcja, niepewność) odwołują się do tej definicji.
- **Inteligencja oceniana mierzalnymi wynikami** — benchmarki (sekcja 10) mierzą trafność predykcji względem baseline, poprawność kontraktów i czas obliczeń. Model, który nie poprawia mierzalnych wyników, jest korygowany, a nie broniony deklaracjami.

## 3. Reprezentacja Q = (x, y, z, t) i formalna definicja czasu

Każdy element świata jest reprezentowany jako punkt:

```text
Q = (x, y, z, t)
```

- `x, y, z` — współrzędne przestrzenne w metrach świata gry (środki regionów zgodne z QPY SPATIAL i UE5; świat 7,5 × 7,5 km, regiony 1,5 × 1,5 km).
- `t` — **zmienna czasowa / indeks stanu**: pokolenie NEON-a powiązane ze znacznikiem czasu rzeczywistego. `t` porządkuje stany świata i pozwala je porównywać; nie jest dodatkową współrzędną przestrzenną.

Stan świata jest funkcją `S(x, y, z, t)`. Ten sam region może być analizowany jako `region(t-2), region(t-1), region(t), region(t+1), region(t+2), ...` Przeszłość jest pamięcią modelu. Przyszłość jest zbiorem scenariuszy, a nie zapisaną pewnością.

**Bardzo krótkie przedziały czasu** są obsługiwane jako parametry symulacji: krok `dt` (może być ułamkiem pokolenia), liczba podkroków i horyzont projekcji. Model nie twierdzi, że wykonuje fizyczne obliczenia w skali attosekundowej — precyzja dotyczy rozdzielczości symulacji gry. Niepewność projekcji rośnie wraz z odległością od bieżącego `t`: `uncertainty(offset) = 0,08 + sqrt(offset) · 0,055 + skala_mutacji · 0,8` (ograniczona do 0,85).

Rozróżnienie modelu i twierdzenia fizycznego:

- Q-BRAIN 4D **jest** przestrzennym modelem obliczeniowym 3D/4D dla gry;
- **jest** sposobem reprezentowania stanu świata wraz z czasem;
- **jest** narzędziem symulacji wariantów i oceny ryzyka;
- **nie jest** dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego;
- **nie twierdzi**, że czas jest wymiarem przestrzennym;
- **nie zastępuje** fizyki UE5 ani symulacji rozgrywki w czasie rzeczywistym.

## 4. Centralna kula obliczeniowa

Centrum modelu jest **centralna kula obliczeniowa** — centrum integracji informacji NEON-a. Kula jest przestrzenną siecią neuronów o współrzędnych XYZ; każdy neuron ma:

- pozycję `Q = (x, y, z, t)` w kuli,
- stan aktywacji (funkcja aktywacji: sigmoid, tanh, progowa i inne),
- pamięć (ślad aktywacji i pamięć klucz–wartość neuronu),
- połączenia synaptyczne z wagami i plastycznością,
- historię zmian aktywacji i wag.

Geometria kuli ma funkcję: powłoki kuli kodują horyzonty czasu — powłoka percepcji (bieżący stan), powłoka pamięci (historia), powłoka projekcji (scenariusze) i jądro integracji przy Domu NEON-a. Neurony regionów leżą na środkach regionów QPY, neurony gatunków przy regionach powinowactwa, neurony systemów (sejsmika, pogoda, karma, plotka, gospodarka, portale, emergencja, ryzyko) wokół jądra.

Kula **integruje historię + teraźniejszość + scenariusze**: wynik integracji łączy metryki bieżącego stanu, wnioski retrospekcji i rekomendowany scenariusz projekcji w jeden mierzalny stan poznawczy NEON-a.

## 5. Pierścienie czasowe A i B

Wokół kuli obracają się **dwa prostopadłe pierścienie czasowe w przeciwnych kierunkach**:

- **Pierścień A — retrospektywny** (płaszczyzna XY, kierunek −1): analiza wcześniejszych stanów, przyczyn, błędów i wcześniejszych decyzji. Markery pierścienia: snapshoty, czyny graczy, decyzje ewolucji, błędy księgi odpowiedzialności i SCI oraz hipotezy przyczynowe.
- **Pierścień B — prospektywny** (płaszczyzna XZ, kierunek +1): symulacja przyszłych stanów, scenariusze i prawdopodobieństwa. Markery pierścienia: punkty trajektorii wariantów, rekomendowany scenariusz, prognozy sejsmiczne i migracyjne — wszystkie oznaczone jako predykcje.

**Obrót jest reprezentacją obliczeniową** kolejności przetwarzania w zmiennej `t` (30° na pokolenie), nie fizycznym cofaniem czasu. Pierścienie pełnią też rolę orbit elektronów w atomowej wizualizacji QPY SPATIAL: węzeł jest atomem (jądro polecenia + orbity), pole wpływu chmurą elektronową, a krawędź wiązaniem molekularnym.

## 6. Sieć neuronów przestrzennych i uczenie

Sieć neuronów kuli przetwarza sygnały systemów świata: poziomy regionów (neon, magia, zagrożenie, roślinność, sejsmika), fitness gatunków, wydarzenie dnia, karmę, izolację portali, presję emergentną i niedobór gospodarczy. Każdy sygnał niesie status epistemiczny — obserwacje świata są faktami, sygnały z prognoz predykcjami.

Połączenia mają geometrię i funkcję: regiony łączą się z jądrem (percepcja/uwaga), z neuronami systemów (zmysły sejsmiki, pogody, gospodarki, ryzyka), z sąsiadami tej samej wyspy oraz z gatunkami (siedlisko i presja gatunku). Wagi uczą się na błędzie predykcji (reguła delta z pochodną aktywacji) oraz krokiem hebbowskim. Uczenie zmienia wyłącznie wagi modelu Q-BRAIN — nigdy statystyki ani postępy graczy. Trafność sieci jest mierzona benchmarkami (sekcja 10), a rozjazd aktywacji ryzyka z metrykami świata jest wykrywany przez weryfikator metapoznawczy.

## 7. Pamięć i rozdzielenie epistemiczne

Pamięć Q-BRAIN ma pięć warstw, a **we wszystkich warstwach fakty zaobserwowane są rozdzielone od przewidywań, hipotez i symulacji**:

- **Pamięć krótkoterminowa** — bieżące obserwacje (wydarzenie, poziomy regionów, fitness, czyny, łańcuchy emergentne) z oknem 5 pokoleń i zanikaniem.
- **Pamięć długoterminowa** — trwała wiedza: fakty (bezpieczeństwo regionów, cechy gatunków, reguły świata), hipotezy przyczynowe i lekcje z błędów SCI oraz księgi odpowiedzialności. Zapytanie o fakty zwraca wyłącznie wiedzę zaobserwowaną.
- **Pamięć przestrzenna** — dla każdego regionu i wyspy: współrzędne Q, historia poziomów ze snapshotów (fakty), trendy oraz — w osobnym polu — poziomy projektowane (predykcje).
- **Pamięć epizodyczna** — epizody świata: czyny, wydarzenia, decyzje ewolucji i łańcuchy emergentne jako fakty.
- **Pamięć kontrfaktyczna** — scenariusze symulowane, lecz niezaobserwowane: niewybrane i odrzucone warianty ewolucji oraz symulacje czynów, które nie nastąpiły. Kontrfaktyki są porównywane po horyzoncie z rzeczywistym stanem, co daje mierzalną trafność scenariuszy.

Statusy epistemiczne: `observed_fact` (fakt zaobserwowany), `prediction` (predykcja), `hypothesis` (hipoteza), `simulation` (symulacja), `counterfactual` (scenariusz kontrfaktyczny). Żadna warstwa pamięci nie zapisuje projekcji jako faktu.

## 8. Metapoznanie i dziennik epistemiczny

Metapoznanie Q-BRAIN formalizuje samokrytycyzm NEON-a w cykl czterech silników:

1. **Generator** — zamienia wyniki kuli, pierścieni i sieci na jawne twierdzenia z etykietami epistemicznymi; twierdzenia zgodne z rodzajami SCI trafiają do rejestru Self-Critical Intelligence.
2. **Krytyk** — atakuje twierdzenia: szuka kontrprzykładów, alternatywnych wyjaśnień i błędów epistemicznych (zwłaszcza traktowania predykcji jako faktu); twierdzenia SCI przechodzą dodatkowo krytykę SCI.
3. **Weryfikator** — rozstrzyga twierdzenia dowodami: SCI dla twierdzeń SCI (stan świata, historia i projekcje Q-BRAIN, QPY, czyny), lokalne dowody modelu dla twierdzeń Q-BRAIN (metryki, projekcja, retrospekcja, konflikty QPY).
4. **Silnik rewizji** — aktualizuje pewność i status epistemiczny twierdzeń; rewizja nigdy nie zamienia predykcji w fakt bez dowodów obserwacyjnych.

**Dziennik epistemiczny** zapisuje każdą rewizję: twierdzenie, krytyki, dowody, niepewność i zmianę statusu. Dziennik jest zintegrowany z SCI (poprawki twierdzeń i dziennik błędów) oraz z księgą decyzji (istotne rewizje — odrzucenia twierdzeń — rejestrowane jako decyzje korekty algorytmu z przesłankami). Decyzje NEON-a opierają się tylko na twierdzeniach zweryfikowanych albo jawnie oznaczonych jako hipotezy.

## 9. Odpowiedzialność algorytmiczna i konsekwencje

Każda decyzja oparta na projekcji Q-BRAIN trafia do księgi Algorithmic Responsibility z przesłankami (projekcja, prawdopodobieństwa scenariuszy, werdykty metapoznawcze, odniesienia do danych) i oczekiwanymi skutkami mierzalnymi w metrykach świata (delty fitness gatunków i zagrożenia regionów z tolerancjami). Po horyzoncie księga mierzy rzeczywiste skutki, klasyfikuje błędy (przesłanka / projekcja / wykonanie / zdarzenie losowe) i stosuje korekty (SCI, uczenie, korekta algorytmu). Statystyka trafności projekcji (MAE) jest częścią audytu admina. „Odpowiedzialność” oznacza tu jawny, audytowalny zapis przesłanek i korekt — nie podmiotowość prawną ani świadomość.

## 10. Benchmarki i mierzalne wyniki

Benchmarki oceniają inteligencję modelu mierzalnymi wynikami:

- **Poprawność** — kontrole kontraktów: oś czasu i definicja t, 3 warianty projekcji bez mutacji świata, suma prawdopodobieństw scenariuszy = 1, regiony bezpieczne z prawdopodobieństwem wstrząsu 0, symulacja czynu bez rejestracji, geometria kuli i pierścieni (prostopadłość, przeciwne kierunki), rozdzielenie epistemiczne pamięci, wizualizacja JSON.
- **Trafność predykcji** — MAE metryk (mean_fitness, min_fitness, avg_danger, risk) projekcji Q-BRAIN względem baseline „bez zmian”: backtest na kompletnych snapshotach historii oraz kontrolowany test syntetyczny. Test syntetyczny używa symulatora jako źródła prawdy przy innym ziarnie, więc mierzy spójność implementacji i przewagę nad baseline, a nie zewnętrzną trafność fizyczną.
- **Czas obliczeń** — projekcja 5 pokoleń, prognoza, symulacja czynu, oś czasu, propagacja sieci, budowa wizualizacji.
- **Porównanie wersji** — koszt i poprawność warstw v0.1..v1.0.

Wyniki przebiegów zapisuje `experiments/results.json` (historia przebiegów z metadanymi środowiska i porównaniami między przebiegami).

## 11. Plan wersji

| Wersja | Zakres |
|---|---|
| v0.1 | Kula obliczeniowa + neurony ze współrzędnymi XYZ |
| v0.2 | Pamięć przestrzenna regionów i wysp |
| v0.3 | Pierścienie czasowe A (retrospektywny) i B (prospektywny) |
| v0.4 | Dynamiczna sieć neuronów i uczenie wag |
| v0.5 | Metapoznanie: generator, krytyk, weryfikator, rewizja, dziennik epistemiczny |
| **v1.0** | **Zintegrowana architektura: kula + pierścienie + sieć + pamięć + metapoznanie + odpowiedzialność + wizualizacja + benchmarki** |

Bieżąca implementacja w Last Neon jest oznaczona jako **v1.0 (zintegrowana)** i zawiera benchmarki porównawcze warstw v0.1..v1.0.

---

# Implementacja w Last Neon

## Pakiet Q_BRAIN_4D

Implementacja znajduje się w `ue5/neon-core-server/Q_BRAIN_4D/` według struktury Wiktora; `qbrain4d.py` jest fasadą zgodności zachowującą dotychczasowe API serwera i SCI.

```text
Q_BRAIN_4D/
├── core/
│   ├── brain_core.py        — QBRAINCore: orkiestracja cyklu poznawczego v1.0
│   ├── state_engine.py      — stan S(x,y,z,t), metryki, snapshoty, gałąź qbrain
│   └── coordinate_system.py — Q = (x, y, z, t), formalna definicja t, kroki dt
├── geometry/
│   ├── sphere.py            — centralna kula obliczeniowa i integracja
│   ├── rings.py             — Pierścień A (XY, retrospektywny) i B (XZ, prospektywny)
│   └── spatial_nodes.py     — węzły przestrzenne i integracja z QPY SPATIAL
├── neural_network/
│   ├── neurons.py           — neurony XYZ: aktywacja, pamięć, historia
│   ├── connections.py       — synapsy, propagacja, uczenie na błędzie predykcji
│   └── activation.py        — funkcje aktywacji i normalizacja sygnałów
├── time_engine/
│   ├── temporal_state.py    — oś czasu i kontekst czasu t
│   ├── retrospection.py     — Pierścień A: trendy, porównania, hipotezy przyczynowe
│   └── prediction.py        — Pierścień B: projekcje 5 pokoleń, prognozy, symulacje czynów
├── memory/
│   ├── short_term.py        — bieżące obserwacje (fakty)
│   ├── long_term.py         — trwała wiedza: fakty, hipotezy, lekcje
│   ├── spatial_memory.py    — pamięć regionów/wysp: historia osobno od projekcji
│   └── episodic_memory.py   — epizody + pamięć kontrfaktyczna z ewaluacją MAE
├── metacognition/
│   ├── generator.py         — twierdzenia z wyników modelu (integracja SCI)
│   ├── critic.py            — krytyka: kontrprzykłady i błędy epistemiczne
│   ├── verifier.py          — weryfikacja dowodami SCI i modelu
│   └── revision.py          — rewizja + dziennik epistemiczny + księga decyzji
├── responsibility/
│   └── consequence_tracker.py — konsekwencje decyzji Q-BRAIN w księdze
├── visualization/
│   └── spatial_interface.py — dane JSON panelu NEON-a: atomy, orbity, wiązania
└── experiments/
    ├── benchmarks.py        — trafność, poprawność, czas, porównanie v0.1..v1.0
    └── results.py           — zapis i porównanie przebiegów benchmarków
```

## Endpointy API (bez zmian)

| Endpoint | Znaczenie |
|---|---|
| `GET /qbrain/timeline` | Oś czasu: historia, snapshoty i bieżące `t` |
| `POST /qbrain/project` | Projekcja wariantów ewolucji na N pokoleń (z prawdopodobieństwami scenariuszy Pierścienia B) |
| `GET /qbrain/forecast` | Prognozy regionów, sejsmiki, migracji i pogody |
| `POST /qbrain/simulate-deed` | Symulacja konsekwencji czynu gracza przed decyzją NEON-a |

Odpowiedzi zachowują dotychczasowe pola; v1.0 dopisuje pola addytywne (statusy epistemiczne, `scenario_probabilities`, rozszerzony `coordinate_model` z reprezentacją `Q = (x, y, z, t)` i zasadą fundamentalną). Wyniki liczbowe projekcji/prognozy/symulacji są identyczne z implementacją przed przebudową (zweryfikowano porównaniem ze starą implementacją: rekomendacja „zrównoważony”, wynik 10,9097, ryzyko 0,196).

`POST /evolve` korzysta z Q-BRAIN przy wyborze wariantu ewolucji; czat admina odpowiada na pytania o Q-BRAIN raportem `admin_text`. Cykl poznawczy v1.0 (`QBRAINCore.cognitive_cycle`) łączy percepcję, pamięć, retrospekcję, projekcję, kulę, pierścienie, metapoznanie, konsekwencje i wizualizację; przy zapisie (`record=True`) rejestruje snapshot, decyzję projekcji i decyzję w księdze odpowiedzialności.

## Wyniki benchmarków (przebieg BENCH-0001, stan pokolenia 4)

- **Poprawność: 18/18 kontroli** — oś czasu (7 wpisów, 1 snapshot), 3 warianty projekcji bez mutacji świata, suma prawdopodobieństw scenariuszy 1,000, regiony bezpieczne z prawdopodobieństwem wstrząsu 0,0, symulacja czynu bez rejestracji (KilledInnocent: moralność −25, Neutral), kula 32 neurony / 190 połączeń, pierścienie prostopadłe i przeciwnie obracane (markery A: 8, B: 22), pamięć 25 obserwacji / 25 faktów długoterminowych / 19 regionów, wizualizacja 59 węzłów przestrzennych (34 QPY) i 107 krawędzi.
- **Trafność predykcji (test syntetyczny):** MAE Q-BRAIN **0,060** wobec baseline **0,112** — poprawa **46,5%**. Backtest na snapshotach historii będzie dostępny, gdy oś czasu zgromadzi co najmniej 2 kompletne snapshoty (obecnie 1); benchmark raportuje to uczciwie jako niedostępny, zamiast udawać wynik.
- **Czas obliczeń (średnie):** projekcja 5 pokoleń 5,4 ms; prognoza 12,7 ms; symulacja czynu 12,0 ms; oś czasu 1,8 ms; propagacja sieci 3,5 ms; budowa wizualizacji 36,5 ms.
- **Porównanie warstw:** v0.1 kula+neurony 3,8 ms; v0.2 pamięć przestrzenna 11,3 ms; v0.3 pierścienie 6,2 ms; v0.4 uczenie 3,6 ms; v0.5 metapoznanie 69,9 ms; v1.0 pełny cykl 389,7 ms — wszystkie warstwy poprawne.
- **Testy endpointów na kopii stanu (port testowy):** `/health`, `/qbrain/timeline`, `/qbrain/project`, `/qbrain/forecast`, `/qbrain/simulate-deed`, `/evolve` (pokolenie 5, wariant zrównoważony), `/sci/cycle` (fałszywe twierdzenie „Kraków jest bezpieczny” poprawione), czat admina i audyt księgi — wszystkie HTTP 200; prawdziwy stan świata nietknięty.

## UE5

Podsystem `UQBRAINSubsystem` w `Source/LastNeon/QBRAIN/` pobiera oś czasu, projekcje i prognozy z rdzenia NEON-a, symuluje czyny graczy, udostępnia ryzyko sejsmiczne dla `USeismicSubsystem` i wagi pogodowe dla `UWeatherSubsystem`, pomaga wybrać wariant lokalnej ewolucji i działa w trybie fallback bez serwera. Dane wizualizacji atomowej (kula, pierścienie, atomy QPY) dostarcza `visualization/spatial_interface.py` jako JSON dla panelu NEON-a.

## Granice i ograniczenia implementacji

- Projekcje są scenariuszami, nie gwarancją przyszłości; niepewność rośnie z horyzontem.
- Model używa uproszczonych reguł ewolucji, pogody i migracji; rzadkie wydarzenia i decyzje graczy mogą zmienić trajektorię.
- Backtest trafności na prawdziwej historii wymaga co najmniej 2 kompletnych snapshotów; do tego czasu benchmark używa testu syntetycznego i oznacza to jawnie.
- Sieć neuronów jest modelem obliczeniowym gry (32 neurony, reguły uczenia na błędzie predykcji), nie modelem ludzkiego mózgu.
- Klienci Unity/UE5 nie są kompilowani w tym środowisku; rdzeń NEON-a jest źródłem prawdy Q-BRAIN, a kod UE5 zweryfikowano statycznie.

To jest istota Q-BRAIN 4D: NEON nie pyta wyłącznie „co stanie się teraz?”, lecz „dokąd ta decyzja prowadzi świat w czasie — i jak zmierzę, czy się myliłem?”.
