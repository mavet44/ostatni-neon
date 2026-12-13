# Q-BRAIN 4D — koncepcja i implementacja w Last Neon

> **Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.**

Dokument zawiera pełną specyfikację koncepcji Q-BRAIN 4D autorstwa Wiktora (11 sekcji) oraz sekcję implementacji w grze **Last Neon** (pakiet `Q_BRAIN_4D` v1.0 w rdzeniu NEON-a). Implementacja v1.0 jest oznaczona jako **Q-BRAIN C** — klasyczny punkt startowy projektu; Q-BRAIN Q pozostaje torem badawczym, a Q-BRAIN H jest polityką hybrydowego delegowania po benchmarkowym teście przewagi.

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
- **Warstwy v1.0** — kanoniczny przepływ, samokrytyka i zapis decyzji, backendy C/Q/H, entropia, wirtualna skala Plancka i skala gry, atto (identyczny wynik przy mniejszej liczbie kroków), QPY jako język sterowania oraz wizualizacja zgodna z obrazem Wiktora.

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
│   ├── brain_core.py        — QBRAINCore: kanoniczny przepływ i bramka samokrytyki
│   ├── state_engine.py      — stan S(x,y,z,t), metryki, snapshoty, gałąź qbrain
│   ├── coordinate_system.py — Q = (x, y, z, t), skala gry, wirtualny Planck, atto
│   ├── entropy.py           — entropia naturalna/sztuczna i sterownik emergencji
│   └── quantum_interface.py — backendy Q-BRAIN C/Q/H i test przewagi
├── geometry/
│   ├── sphere.py            — centralna kula obliczeniowa i integracja
│   ├── rings.py             — Pierścień A (XY, retrospektywny) i B (XZ, prospektywny)
│   ├── spatial_nodes.py     — węzły przestrzenne, QPY i siatka neuronów Plancka
│   └── qpy_control.py       — QPY SPATIAL jako język sterowania Q-BRAIN
├── neural_network/
│   ├── neurons.py           — neurony XYZ + neurony siatki Plancka
│   ├── connections.py       — synapsy, propagacja po siatce, uczenie
│   └── activation.py        — funkcje aktywacji i normalizacja sygnałów
├── time_engine/
│   ├── temporal_state.py    — oś czasu, DualClock (makro + atto), kolejka zdarzeń
│   ├── retrospection.py     — Pierścień A: trendy, przyczyny błędów, replay atto
│   ├── prediction.py        — Pierścień B: projekcje/prognozy/czyny w atto
│   └── atto_engine.py       — harmonogram algorytmów NEON-a i Meta Universum
├── memory/
│   ├── short_term.py        — bieżące obserwacje (fakty)
│   ├── long_term.py         — trwała wiedza: fakty, hipotezy, lekcje
│   ├── spatial_memory.py    — pamięć regionów/wysp: historia osobno od projekcji
│   └── episodic_memory.py   — epizody + pamięć kontrfaktyczna z ewaluacją MAE
├── metacognition/
│   ├── generator.py         — twierdzenia z wyników modelu (integracja SCI)
│   ├── critic.py            — krytyka twierdzeń i meta-ocena całego cyklu
│   ├── verifier.py          — weryfikacja dowodami SCI i modelu, analiza pierścieni
│   └── revision.py          — SelfCriticalEngine, rewizja i dziennik epistemiczny
├── responsibility/
│   └── consequence_tracker.py — zapis decyzji, błąd predykcji, kalibracja pewności
├── visualization/
│   └── spatial_interface.py — JSON/SVG: kula-mózg, pierścienie, strumienie, QPY
└── experiments/
    ├── benchmarks.py        — trafność, poprawność, czas, C/Q/H, entropia, Planck, atto, QPY
    └── results.py           — zapis i porównanie przebiegów benchmarków
```

## Kanoniczny przepływ przetwarzania Q-BRAIN

Główny cykl `QBRAINCore.cognitive_cycle` wykonuje etapy dokładnie w kolejności i nazwach podanych przez Wiktora. Każdy etap zwraca jawne wejście, wyjście i status; etapy są zdarzeniami atto, więc silnik przeskakuje puste sloty do następnej funkcji.

```text
WEJŚCIE INFORMACYJNE (dane, obserwacje, sygnały)
→ Q-BRAIN CORE (przestrzenna reprezentacja i integracja)
→ RETROSPEKCJA (historia i pamięć)
→ PROSPEKCJA (predykcja i symulacja)
→ SELF-CRITICAL ENGINE (weryfikacja, korekta, odpowiedzialność)
→ WYNIK / DZIAŁANIE (aktualizacja stanu i pamięci)
```

- **WEJŚCIE INFORMACYJNE** zbiera sygnały świata, czyn gracza, pogodę i zdarzenia emergentne.
- **Q-BRAIN CORE** buduje reprezentację Q=(x,y,z,t), metryki, sieć neuronów, siatkę Plancka, entropię i wstępny program QPY.
- **RETROSPEKCJA** czyta oś czasu, pamięć i przyczyny wcześniejszych błędów; odtwarza historię po znacznikach atto.
- **PROSPEKCJA** liczy projekcje wariantów, prognozy, symulacje czynów, presję emergencji, pierścienie i porównanie backendów C/Q/H.
- **SELF-CRITICAL ENGINE** przepuszcza wynik przez Generator → Krytyk → Weryfikator dowodów → Rewizję → Dziennik epistemiczny i ustawia bramkę działania.
- **WYNIK / DZIAŁANIE** aktualizuje wszystkie warstwy pamięci, w tym kontrfaktyczną; przy `record=True` i otwartej bramce zapisuje snapshot, decyzję projekcji, konsekwencje, budżet entropii i delegację backendu w księdze odpowiedzialności. Gdy bramka blokuje działanie, decyzje działania nie są rejestrowane.

## Q-BRAIN nie ufa samemu sobie

Żaden wynik Q-BRAIN nie trafia do działania bez cyklu samokrytyki:

```text
Generator → Krytyk → Weryfikator dowodów → Silnik rewizji → Dziennik epistemiczny → bramka działania
```

- **Generator** tworzy hipotezy z projekcji, prognoz, retrospekcji, sieci, wejścia, pierścieni, entropii, backendów i twierdzeń admina.
- **Krytyk** szuka sprzeczności, błędów logicznych, brakujących przesłanek i kontrprzykładów; `CycleCritic` ocenia też jakość całego procesu, nie tylko wynik.
- **Weryfikator dowodów** sprawdza poparcie danymi świata, SCI, QPY i metrykami; dla błędów wskazuje przyczynę w Pierścieniu A i konsekwencje w Pierścieniu B.
- **Silnik rewizji** poprawia wynik albo zostawia go bez zmian, gdy krytyka jest nieuzasadniona; refutowane twierdzenia dostają poprawioną treść.
- **Dziennik epistemiczny** jest wspólny z SCI METASeed: zapisuje pierwotne twierdzenie, wejście, przesłanki, rozumowanie, ocenę, dowody, poprawki, niepewność, przyczynę błędu i bramkę działania.

Każda decyzja Q-BRAIN ma zapis w księdze odpowiedzialności: informacje wejściowe, podjętą decyzję, rozumowanie, poziom pewności, przewidywany skutek i — po nowych danych — skutek rzeczywisty. `ConsequenceTracker.evaluate_prediction_error` liczy błąd predykcji i kalibruje pewność kolejnych cykli. Q-BRAIN nie duplikuje SCI: wywołuje istniejące `sci.py` i silnik METASeed rdzenia NEON-a.

Test fałszywej hipotezy „Kraków jest bezpieczny dla domów.” kończy się werdyktem `refuted`: krytyk znajduje krytyczny kontrprzykład sejsmiczny 5/10, weryfikator odrzuca twierdzenie, rewizja poprawia je do wymogu wzmocnień antysejsmicznych, dziennik zapisuje wpis `EPI-00001`, Pierścień A wskazuje pominiętą przesłankę sejsmiczną, a zapis decyzji porównuje skutek przewidywany z rzeczywistym i aktualizuje kalibrację pewności.

## Wizualizacja zgodna z obrazem Wiktora

`visualization/spatial_interface.py` zwraca dane JSON i podgląd SVG odwzorowujące obraz Wiktora: świetlistą kulę-mózg w centrum, dwa pierścienie wokół niej, strumienie danych wpływające i wypływające, ciemne tło obwodów oraz paletę neonowego błękitu (`#39c2ff`, `#7fe7ff`) i złota (`#ffb347`, `#ffd27f`) na ciemnym tle (`#04101f`).

- Neurony kuli są świecącymi punktami; jasność i promień zależą od aktywacji, kolor przechodzi od błękitu do złota.
- Połączenia są świetlistymi liniami; grubość i przezroczystość zależą od wagi synapsy.
- Pierścień A jest błękitny i retrospektywny, Pierścień B złoty i prospektywny; oba mają kierunki obrotu i markery.
- Strumienie wejścia niosą sygnały świata, czyn, emergencję i QPY; strumienie wyjścia niosą rekomendację projekcji, prognozę i bramkę samokrytyki.
- Obiekty QPY są zwracane jako graf do narysowania i edycji dotykowej: admin Marcus może przesuwać obiekty, łączyć je i zmieniać parametry.

Panel NEON-a w grze oraz Dom NEON-a mają odwzorowywać ten wygląd: **kula + dwa pierścienie + strumienie + graf QPY**. W wersji webowej panel rysuje JSON/SVG w canvas lub DOM; w UE5 widget NEON-a mapuje te same dane na punkty, linie, elipsy pierścieni, cząstki strumieni i interaktywne węzły QPY.

## Warianty Q-BRAIN C, Q i H

| Wariant | Status | Rola |
|---|---|---|
| **Q-BRAIN C** | wdrożony, punkt startowy | klasyczny system CPU/GPU/RAM i klasyczne algorytmy; bieżąca implementacja pakietu `Q_BRAIN_4D` v1.0 |
| **Q-BRAIN Q** | tor badawczy | rzeczywiste układy kwantowe tylko do określonych operacji, np. optymalizacji wag połączeń i przeszukiwania scenariuszy; wymaga sprzętu kwantowego i algorytmów kwantowych |
| **Q-BRAIN H** | polityka hybrydowa wdrożona | klasyczny system zarządza pamięcią, przestrzenią i logiką; procesor kwantowy może wykonywać wybrane zadania tylko po benchmarkowym wykazaniu rzeczywistej przewagi |

Kod: `ClassicalBackend` (Q-BRAIN C) wykrywa środowisko CPU/RAM i opcjonalne GPU; `QuantumBackendStub` (Q-BRAIN Q) jawnie zgłasza brak sprzętu i nie udaje obliczeń kwantowych; `HybridBackend` (Q-BRAIN H) porównuje wynik i czas C vs kandydat Q per operacja. Bez sprzętu przewaga jest oznaczona jako **niewykazana**, zadanie zostaje klasyczne, a decyzja delegacji trafia do księgi odpowiedzialności z przesłankami benchmarku. Wyniki C są linią bazową dla przyszłego sprzętu Q.

## Logika emergencji i entropia

System jest oparty na logice emergencji i entropii inspirowanej naturą i kosmosem — jako model obliczeniowy gry, nie fizyka.

- **Entropia naturalna świata** mierzy nieporządek gry: rozkłady pól regionów, pogodę, presję zniszczeń, dyspersję gatunków, chaos zdarzeń i rozkład ciał, gdy dane ciał są dostępne.
- **Entropia sztuczna NEON-a** jest kontrolowanym wstrzykiwaniem nowości z budżetem: kandydatury zdarzeń, eksploracja wariantów i temperatura scenariuszy.
- **Sterownik entropii** utrzymuje dynamiczną równowagę porządku i chaosu. Zbyt niska entropia oznacza świat zastygły: NEON zwiększa sztuczną entropię, obniża próg emergencji i spłaszcza prawdopodobieństwa scenariuszy. Zbyt wysoka entropia oznacza chaos: NEON podnosi próg, przyspiesza wygaszanie łańcuchów i wyostrza scenariusze.
- Entropia jest sygnałem w predykcji Q-BRAIN i ewaluacji emergentnej; decyzje budżetu entropii trafiają do księgi odpowiedzialności. Benchmark mierzy entropię, zachowanie sterownika oraz wpływ na MAE predykcji i różnorodność zdarzeń.

## Wirtualna skala Plancka i dokładny kod 3D/4D

Wirtualna skala Plancka jest podstawą dyskretyzacji obliczeniowej gry:

- wirtualna długość Plancka: **0,001 m**; **1 m = 1000 vP**; komórka świata 1 m = 1000 vP;
- wirtualny czas Plancka: **1/1024 pokolenia** jako najmniejszy indeks siatki czasu w modelu;
- współrzędne `Q=(x,y,z,t)` są kwantowane do siatki Plancka; poziomy LOD: planck, microcell, voxel, chunk, district, region, island, world;
- operacje 3D liczą odległości, relacje przestrzenne, pola i najbliższe punkty; operacje 4D liczą trajektorie stanów, interpolację i retrospekcję/predykcję na siatce czasu;
- neurony siatki Plancka stoją w węzłach przestrzennych, łączą się z sąsiadami i propagują aktywację; gęstość jest adaptacyjna: gęściej przy zdarzeniach i hotspotach, rzadziej w pustych obszarach.

Uczciwy status: wirtualna skala Plancka jest obliczeniową dyskretyzacją inspirowaną skalą Plancka i dopasowaną do gry. Nie jest symulacją fizyki w rzeczywistej skali Plancka (10^-35 m) ani obliczeniami attosekundowymi w czasie rzeczywistym.

## Skala gry

| Poziom | Skala przestrzenna | Znaczenie |
|---:|---|---|
| 0 | wirtualna jednostka Plancka (vP) = 0,001 m | najmniejsza komórka obliczeniowa siatki 3D/4D |
| 1 | komórka świata = 1 m = 1000 vP | blok terenu/budowy |
| 2 | obiekt/postać: gracz ok. 1,8 m, budynek 5–30 m, drzewo 3–15 m | obiekty rozgrywki |
| 3 | strefa/POI 50–500 m | miejsca, zadania, pola lokalne |
| 4 | wyspa 1–3 km; archipelag 7 wysp | regiony i podróże morskie |
| 5 | świat Meta Universum ok. 7,5 × 7,5 km, obwód ok. 30 km | obejście ok. 5–6 h marszu przy 1,4 m/s |

Skala czasowa: krok symulacji makro 1/30 s (30 FPS); czas świata jest czasem rzeczywistym gracza dla dnia/nocy; wirtualny czas Plancka jest najmniejszym indeksem stanu `t`; pokolenie ewolucji NEON-a = 1 dzień; rozkład ciał = 30 min–3 h czasu gry. Skala neuronowa: węzły co komórkę świata w strefach aktywnych, rzadsze poza nimi; LOD siatki: lokalna (strefa gracza), wyspowa, światowa. Konwersje `vP ↔ m ↔ komórka ↔ wyspa` oraz `czas gry ↔ indeks t` są testowane w benchmarkach.

## Dwa czasy: makro i atto

Wybrano **atto-czas** jako drugi czas systemu.

- **Czas makro** jest zwykłym czasem gry/rzeczywistym: krok 1/30 s, dzień/noc z zegara gracza, pokolenie = 1 dzień.
- **Atto-czas** jest mikro-czasem obliczeniowym kodu: najmniejszymi krokami wykonania funkcji, zdarzeń i decyzji. Jest parametrem symulacji, nie rzeczywistym obliczeniem attosekundowym.
- Silnik atto nie wykonuje pustych kroków. Każde działanie ma znacznik atto; silnik przeskakuje bezpośrednio do następnego działania/funkcji, wykonuje pełną funkcję i aktualizuje stan makro.
- `DualClock` łączy makro i atto, `EventQueue` wykonuje przeskoki, predykcja używa atto do szybkich symulacji wariantów, a retrospekcja odtwarza historię po znacznikach atto.

Benchmark wymaga identycznego wyniku liczbowego dla wykonania krok-po-kroku i atto; zmienia się tylko liczba wykonanych kroków i czas.

## Kod w atto: algorytmy NEON-a i universum

Kod w atto napędza algorytmy NEON-a i całe Meta Universum:

- cykl Q-BRAIN (wejście → core → retrospekcja → prospekcja → self-critical → działanie) jest harmonogramem zdarzeń atto;
- ewolucja gatunków, łańcuchy emergentne, karma, sejsmika i pogoda są zdarzeniami w kolejce atto z przeskakiwaniem do następnej funkcji;
- Meta Universum (wyspy, regiony, portale, migracje, handel) jest krokowane zdarzeniami atto; makro-czas tylko prezentuje wynik (dzień/noc, animacja), obliczenia idą w atto;
- `time_engine/atto_engine.py` zawiera kolejkę, przeskoki, harmonogram algorytmów NEON-a i symulację dnia universum.

## QPY SPATIAL jako język sterowania

Zasada: każdy obiekt przestrzenny jest jednocześnie strukturą danych i operatorem obliczeniowym. Admin Marcus może przesuwać obiekty, łączyć je i ustalać parametry — ten sam algorytm działa niezależnie od układu przestrzennego. Geometria jest programem.

| Obiekt QPY | Rola |
|---|---|
| Sphere | Centralny stan |
| Node | Jednostka informacji |
| Link | Relacja |
| Ring | Proces cykliczny |
| Vector | Kierunek przepływu |
| Gate | Warunek logiczny |
| Field | Obszar oddziaływania |
| TimeNode | Stan w określonym kroku |

Program QPY jest grafem tych obiektów sterującym cyklem Q-BRAIN. `Gate` ocenia warunek i zmienia temperaturę scenariuszy, niepewność, karę ryzyka i bramkę działania; `Vector` kieruje przepływ aktywacji; `Field` stosuje oddziaływanie w obszarze; `Ring` wykonuje proces cykliczny; `TimeNode` przechowuje stan kroku `t`. Zmiana układu lub parametrów zmienia zachowanie bez zmiany kodu.

Edycja przez admina: `POST /qpy/node` dodaje, przesuwa (`operation=move`) i zmienia parametry (`operation=set_parameters`) obiektów Sphere/Node/Ring/Gate/Field/TimeNode/Vector; `POST /qpy/edge` dodaje i aktualizuje Link/Vector. Każda edycja przechodzi cykl samokrytyki SCI i trafia do księgi odpowiedzialności jako `admin_command` z przesłankami: wynik SCI, konflikty i kontrola QPY. Konflikty obiektów są samokrytyką: niszczący Field w regionie bezpiecznym blokuje działanie, Gate bez warunku i TimeNode poza horyzontem dają ostrzeżenia.

Panel NEON-a w grze ma pokazywać graf QPY jak na obrazie Wiktora i pozwalać Marcusowi przesuwać obiekty dotykiem. W wersji webowej dotyk przeciąga węzeł, łączy obiekty i otwiera edytor parametrów; w UE5 ten sam JSON steruje widgetem 3D/2D Domu NEON-a. Zmiana parametru Gate przez endpoint zmienia predykcję: test endpointowy zmienił wynik rekomendacji z 10,9097 na 10,7447 przy temperaturze scenariuszy 1,25, a po przywróceniu progu wynik wrócił do 10,9097.

## Endpointy API (bez zmian)

| Endpoint | Znaczenie |
|---|---|
| `GET /qbrain/timeline` | Oś czasu: historia, snapshoty i bieżące `t` |
| `POST /qbrain/project` | Projekcja wariantów ewolucji na N pokoleń (z prawdopodobieństwami scenariuszy Pierścienia B) |
| `GET /qbrain/forecast` | Prognozy regionów, sejsmiki, migracji i pogody |
| `POST /qbrain/simulate-deed` | Symulacja konsekwencji czynu gracza przed decyzją NEON-a |

Odpowiedzi zachowują dotychczasowe pola; v1.0 dopisuje pola addytywne: statusy epistemiczne, `scenario_probabilities`, `coordinate_model`, `game_scale`, `dual_clock`, `entropy`, `qpy_control`, `atto_execution` i `scenario_temperature`. Bazowe wyniki liczbowe projekcji/prognozy/symulacji pozostają zgodne z implementacją przed przebudową przy neutralnej entropii i bramce QPY: rekomendacja „zrównoważony”, wynik 10,9097, ryzyko 0,196, prawdopodobieństwa scenariuszy łagodny 0,2128 / zrównoważony 0,4134 / odważny 0,3738. Entropia i QPY mogą celowo zmienić wynik, gdy ich parametry sterujące nie są neutralne.

Endpointy powiązane: `GET /qpy/program`, `POST /qpy/evaluate`, `POST /qpy/node`, `POST /qpy/edge`, `GET /qpy/conflicts`, `GET /emergent`, `POST /emergent/evaluate`, `GET /emergent/forecast`, `POST /sci/cycle`, `GET /responsibility/audit`. `POST /evolve` korzysta z Q-BRAIN przy wyborze wariantu ewolucji; czat admina odpowiada na pytania o Q-BRAIN raportem `admin_text`.

## Wyniki benchmarków (przebieg BENCH-0005, stan pokolenia 4)

- **Poprawność: 30/30 kontroli** — oś czasu, projekcja bez mutacji świata, prawdopodobieństwa scenariuszy, regiony bezpieczne, symulacja czynu bez rejestracji, kula/pierścienie, pamięć epistemiczna, wizualizacja Wiktora, Q-BRAIN C, konwersje skali gry, kwantowanie Plancka, entropia, atto, QPY, backendy, kanoniczny przepływ i bramka samokrytyki.
- **Trafność predykcji (test syntetyczny):** MAE Q-BRAIN **0,060** wobec baseline **0,1122** — poprawa **46,52%**. Backtest na snapshotach historii nadal wymaga co najmniej 2 kompletnych snapshotów; benchmark oznacza go jako niedostępny, zamiast udawać wynik.
- **Czas obliczeń (średnie):** projekcja 5 pokoleń 10,184 ms; prognoza 16,967 ms; symulacja czynu 19,304 ms; oś czasu 3,294 ms; propagacja sieci 17,219 ms; budowa wizualizacji 109,866 ms.
- **Porównanie warstw:** v0.1 21,081 ms; v0.2 24,406 ms; v0.3 18,361 ms; v0.4 18,301 ms; v0.5 99,563 ms; v1.0 676,837 ms — wszystkie warstwy poprawne.
- **Backendy C/Q/H:** `optimize_weights` i `search_scenarios` przeszły jako linia bazowa C; Q jest `unavailable`, przewaga kwantowa **niewykazana**, H wybiera Q-BRAIN C. Środowisko testowe: Python 3.12.3, CPU 4, RAM 7997 MB, GPU niedostępne i niewymagane.
- **Entropia:** entropia efektywna 0,554, tryb `maintain_balance`; sterownik niski zwiększa sztuczną entropię (temperatura 1,21), wysoki stabilizuje (temperatura 0,825); MAE predykcji entropia on/off = 0,060/0,060 w bieżącym stanie równowagi; projekcja emergencji objęła 2 łańcuchy i systemy economy/rumor/seismic/weather.
- **Planck/skala gry:** konwersje 1 m = 1000 vP; siatka sparse 19 węzłów/38 krawędzi, adaptive 59/208, dense 187/748, planck 187/748; błąd aproksymacji pola 0,0 w teście kwantowania próbek; czasy średnie 4,273–23,457 ms zależnie od gęstości.
- **Atto:** predykcja atto i krok-po-kroku mają identyczny wynik liczbowy; atto wykonało 15 kroków i pominęło 15348 pustych slotów. Dzień universum atto i krok-po-kroku mają identyczny hash wyniku; redukcja kroków 822,867×.
- **Kanoniczny przepływ:** test czyn + pogoda + zdarzenie emergentne przeszedł etapy WEJŚCIE INFORMACYJNE → Q-BRAIN CORE → RETROSPEKCJA → PROSPEKCJA → SELF-CRITICAL ENGINE → WYNIK / DZIAŁANIE; czyn KilledInnocent: moralność −25, Neutral; pamięć kontrfaktyczna zapisana.
- **Samokrytyka:** fałszywa hipoteza o bezpieczeństwie Krakowa została odrzucona (`refuted`), poprawiona i zapisana w dzienniku; zapis decyzji porównał skutek przewidywany z rzeczywistym i zaktualizował kalibrację pewności.
- **QPY:** dodanie Gate progiem 0,01 przez endpoint zmieniło wynik projekcji 10,9097 → 10,7447 i temperaturę 1,0 → 1,25; aktualizacja progu do 0,99 przywróciła 10,9097. Niszczący Field w Bielsku-Białej dał bramkę `block_action`, 2 błędy i 2 ostrzeżenia konfliktów oraz decyzję księgi.
- **Testy endpointów na kopii stanu (port testowy):** `/health`, `/qbrain/timeline`, `POST /qbrain/project`, `GET /qbrain/forecast`, `/qbrain/simulate-deed`, `/qpy/program`, `/qpy/evaluate`, `/qpy/node`, `/qpy/edge`, `/qpy/conflicts`, `/emergent`, `/emergent/evaluate`, `/emergent/forecast`, `/sci/cycle`, `/responsibility/audit`, `/evolve` — HTTP 200; prawdziwy stan stagingu nietknięty (pokolenie 4, `updated_at` 2026-12-13T08:36:31+00:00, bez klucza `qbrain` przed startem prawdziwego serwera).

## UE5 i panel NEON-a

Podsystem `UQBRAINSubsystem` w `Source/LastNeon/QBRAIN/` pobiera oś czasu, projekcje i prognozy z rdzenia NEON-a, symuluje czyny graczy, udostępnia ryzyko sejsmiczne dla `USeismicSubsystem` i wagi pogodowe dla `UWeatherSubsystem`, pomaga wybrać wariant lokalnej ewolucji i działa w trybie fallback bez serwera.

Panel NEON-a i Dom NEON-a konsumują JSON z `visualization/spatial_interface.py`: `visual.sphere` rysuje świecące neurony i połączenia kuli-mózgu, `visual.rings` rysuje Pierścień A/B z kierunkami obrotu, `visual.streams` rysuje strumienie wejścia/wyjścia, `visual.qpy` rysuje obiekty QPY do edycji dotykowej, `visual.planck_grid` rysuje siatkę Plancka, a `visual.self_critical`, `visual.entropy`, `visual.backend`, `visual.dual_clock` i `visual.game_scale` zasilają bramkę samokrytyki, entropię, wariant C/Q/H, zegary makro/atto i skalę gry. W UE5 te same dane mapują się na widgety/aktory panelu: punkty i linie dla neuronów, elipsy dla pierścieni, cząstki dla strumieni, ramki Gate dla warunków logicznych i przeciągane węzły QPY dla edycji Marcusa. Typy UE5 `QBRAINTypes.h` zawierają struktury statusu backendu, entropii, skali Plancka, DualClock/atto, kontroli QPY i podsumowania wizualizacji; pełne rysowanie widgetu wymaga jeszcze mapowania w edytorze UE5, a kontrakt JSON rdzenia jest źródłem prawdy.

## Granice i ograniczenia implementacji

- Projekcje są scenariuszami, nie gwarancją przyszłości; niepewność rośnie z horyzontem.
- Model używa uproszczonych reguł ewolucji, pogody i migracji; rzadkie wydarzenia i decyzje graczy mogą zmienić trajektorię.
- Backtest trafności na prawdziwej historii wymaga co najmniej 2 kompletnych snapshotów; do tego czasu benchmark używa testu syntetycznego i oznacza to jawnie.
- Sieć neuronów jest modelem obliczeniowym gry (91 neuronów z siatką Plancka w bieżącym stanie, reguły uczenia na błędzie predykcji), nie modelem ludzkiego mózgu.
- Q-BRAIN Q nie ma sprzętu kwantowego w projekcie; benchmark wykazuje brak przewagi Q i zostawia C jako linię bazową. H deleguje do Q tylko po przyszłym benchmarku na rzeczywistym sprzęcie.
- Wirtualna skala Plancka i atto-czas są parametrami symulacji gry, nie fizyką Plancka ani obliczeniami attosekundowymi w czasie rzeczywistym.
- Entropia jest mierzalnym modelem nieporządku gry inspirowanym naturą/kosmosem, nie termodynamiką świata fizycznego.
- Klienci Unity/UE5 nie są kompilowani w tym środowisku; rdzeń NEON-a jest źródłem prawdy Q-BRAIN, a kod UE5 zweryfikowano statycznie. Panel UE5 wymaga mapowania nowych pól JSON na widgety w edytorze.

To jest istota Q-BRAIN 4D: NEON nie pyta wyłącznie „co stanie się teraz?”, lecz „dokąd ta decyzja prowadzi świat w czasie — i jak zmierzę, czy się myliłem?”.
