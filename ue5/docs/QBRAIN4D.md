# Q-BRAIN 4D — model obliczeniowy NEON-a

## Definicja

> Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.

Q-BRAIN 4D jest modelem obliczeniowym mózgu NEON-a w grze **Last Neon**. NEON nie traktuje świata wyłącznie jako bieżącego obrazu 3D. Oblicza go jako stan przestrzenny powiązany z osią czasu `t`: pamięta wcześniejsze stany, analizuje bieżący stan i symuluje możliwe przyszłe stany. Dzięki temu decyzja NEON-a może uwzględniać nie tylko to, co dzieje się teraz, lecz także przewidywane konsekwencje decyzji w kolejnych pokoleniach świata.

Nazwa „4D” oznacza w tym projekcie **3D + czas jako zmienną obliczeniową**. Nie jest to twierdzenie, że istnieje dodatkowy fizyczny wymiar przestrzenny, ani dowód na taki wymiar. Q-BRAIN 4D jest narzędziem obliczeniowym gry: porządkuje dane świata w czasie, buduje scenariusze i ocenia ich ryzyko.

## Zasady modelu

### 1. Przestrzeń 3D

Warstwa przestrzenna opisuje świat Meta Universum w danym momencie:

- regiony Polski i ich granice;
- pozycje miast, miasteczek, ruin, dróg, portali i punktów zainteresowania;
- tereny: niziny, góry, jeziora, rzeki, puszczę i wybrzeże;
- poziomy regionów: neon, magia, zagrożenie, roślinność i aktywność sejsmiczna;
- gatunki stworzeń, ich fitness i cechy;
- graczy, ich czyny, ścieżki losu i zadania;
- wydarzenia świata, pogodę, portale i skutki trzęsień ziemi.

W implementacji rdzenia NEON-a przestrzeń jest reprezentowana głównie przez `regions`, `species`, `event`, `portals`, `players` oraz historię czynów. W UE5 odpowiadają jej między innymi `UWorldMapSubsystem`, `UNeonWorldSubsystem`, `UWeatherSubsystem` i `USeismicSubsystem`.

### 2. Czas jako zmienna obliczeniowa `t`

Czas nie jest w Q-BRAIN 4D dodatkową osią przestrzenną. Jest zmienną, która pozwala porządkować i porównywać stany świata:

```text
stan świata = S(x, y, z, t)
```

W praktyce gry `t` obejmuje:

- pokolenie świata NEON-a;
- datę i godzinę rzeczywistą;
- historię snapshotów świata;
- historię czynów graczy;
- historię wydarzeń, korekt algorytmu i decyzji samokrytycznych;
- horyzont projekcji, na przykład następne 5 pokoleń;
- niepewność rosnącą wraz z odległością projekcji od bieżącego `t`.

Ten sam region może więc być analizowany jako:

```text
region(t-2), region(t-1), region(t), region(t+1), region(t+2), ...
```

Przeszłość jest pamięcią modelu. Przyszłość jest zbiorem scenariuszy, a nie zapisaną pewnością.

### 3. Rozróżnienie modelu i twierdzenia fizycznego

Q-BRAIN 4D:

- **jest** przestrzennym modelem obliczeniowym 3D/4D dla gry;
- **jest** sposobem reprezentowania stanu świata wraz z czasem;
- **jest** narzędziem symulacji wariantów i oceny ryzyka;
- **nie jest** dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego;
- **nie twierdzi**, że czas jest wymiarem przestrzennym;
- **nie zastępuje** fizyki UE5 ani symulacji rozgrywki w czasie rzeczywistym.

To rozróżnienie jest częścią definicji modelu i powinno pozostać widoczne w dokumentacji, interfejsie admina i raportach NEON-a.

## Architektura Q-BRAIN 4D

Q-BRAIN składa się z czterech warstw.

### Warstwa 1: percepcja 3D

NEON pobiera bieżący stan przestrzeni:

- regiony i ich poziomy;
- gatunki i fitness;
- wydarzenie dnia;
- aktywność sejsmiczną;
- portale;
- graczy i ich moralność;
- pogodę oraz dane z podsystemów UE5.

Percepcja odpowiada na pytanie: **„Jaki jest świat w bieżącym t?”**

### Warstwa 2: pamięć czasowa

NEON przechowuje oś czasu świata:

- snapshoty kolejnych pokoleń;
- wpisy historyczne z logu świata;
- czyny graczy;
- trzęsienia ziemi i inne wydarzenia;
- korekty algorytmu;
- decyzje samokrytyczne;
- wcześniejsze projekcje i ich wyniki.

Pamięć odpowiada na pytanie: **„Jak świat doszedł do bieżącego stanu?”**

Starsze wpisy historyczne mogą być niepełne. Q-BRAIN oznacza je jako obserwacje historyczne, a nie pełne snapshoty, jeżeli nie zawierają wszystkich danych przestrzennych.

### Warstwa 3: symulacja przyszłości

NEON tworzy warianty przyszłości na określony horyzont, na przykład 5 pokoleń:

- wariant łagodny;
- wariant zrównoważony;
- wariant odważny.

Każdy wariant jest symulowany krok po kroku. Model oblicza między innymi:

- średni i minimalny fitness gatunków;
- ryzyko wymarcia lub marginalizacji słabego gatunku;
- przewagę lidera;
- zmiany neon/magia/zagrożenie/roślinność;
- ryzyko sejsmiczne i ryzyko dla domów graczy;
- niestabilność regionów;
- prawdopodobne migracje stworzeń;
- niepewność projekcji.

Symulacja odpowiada na pytanie: **„Co może się wydarzyć, jeśli NEON wybierze ten wariant?”**

### Warstwa 4: decyzja

NEON porównuje warianty w całym horyzoncie, a nie tylko w pierwszym kroku. Wariant może zostać odrzucony, jeżeli projekcja wykazuje na przykład:

- spadek fitness słabego gatunku do poziomu krytycznego;
- nadmierną przewagę lidera;
- wysokie ryzyko sejsmiczne dla domów;
- destabilizację wielu regionów;
- wysoką niepewność przy jednocześnie wysokim ryzyku.

Decyzja odpowiada na pytanie: **„Który scenariusz jest najlepszym bilansem rozwoju i bezpieczeństwa?”**

## Samokrytycyzm oparty o projekcję

Wcześniejszy samokrytycyzm NEON-a oceniał trzy warianty głównie na podstawie bieżącego stanu i jednego kroku ewolucji. Q-BRAIN 4D rozszerza tę ocenę o trajektorię w czasie.

Przykład:

- wariant odważny może wyglądać dobrze po jednym pokoleniu;
- po pięciu pokoleniach może jednak prowadzić do ucieczki lidera, spadku słabego gatunku i wzrostu zagrożenia;
- Q-BRAIN wykrywa ten późniejszy koszt przed podjęciem decyzji;
- NEON wybiera wariant zrównoważony albo odrzuca wariant odważny jako zbyt ryzykowny.

Samokrytycyzm Q-BRAIN obejmuje więc:

1. wygenerowanie wariantów;
2. symulację każdego wariantu na horyzoncie czasu;
3. wykrycie ryzyk w trajektorii;
4. odrzucenie wariantów niebezpiecznych;
5. wybór wariantu o najlepszym bilansie;
6. zapisanie uzasadnienia i niepewności.

## Zastosowania w grze

### Ewolucja świata

NEON wybiera wariant ewolucji na podstawie projekcji kilku pokoleń. Model stosuje też zabezpieczenia wynikające z obserwacji:

- hamulec lidera przy nadmiernej przewadze fitness;
- ochronę niszy słabych gatunków;
- ograniczenie kary zimowej dla gatunków wytrzymałych.

### Prognoza sejsmiczna

Q-BRAIN oblicza ryzyko trzęsień dla każdego regionu w horyzoncie czasu. Regiony bezpieczne pozostają bezpieczne: prognoza nie tworzy sejsmiki tam, gdzie aktywność wynosi 0. Bielsko-Biała i Wrocław pozostają zawsze bezpieczne zgodnie z decyzją admina.

Prognoza może wpływać na harmonogram `USeismicSubsystem`, ale nie omija reguł stref sejsmicznych ani cooldownu silnych wstrząsów.

### Migracje stworzeń

Model ocenia presję migracyjną gatunków na podstawie fitness, cech oraz atrakcyjności regionów. Na przykład:

- gatunki wrażliwe na magię mogą podążać ku regionom o wysokiej magii;
- gatunki odporne na mróz mogą lepiej znosić chłodniejsze regiony;
- gatunki wytrzymałe mogą utrzymywać się w regionach o wyższym zagrożeniu;
- gatunki świetliste mogą koncentrować się przy neonowych ruinach i jeziorach.

Prognoza migracji jest wnioskiem modelu, a nie bezpośrednią obserwacją pozycji każdego stworzenia.

### Pogoda

Q-BRAIN prognozuje prawdopodobieństwa pogody i trendy temperatury na kolejne dni. `UWeatherSubsystem` może wykorzystać prognozę jako wagę przy deterministycznym wyborze pogody dnia. Wydarzenie NEON-a „Burza neonowa” nadal ma pierwszeństwo.

### Czyny graczy i fabuła

Przed reakcją na czyn gracza NEON może wykonać symulację konsekwencji:

```text
czyn gracza -> zmiana moralności -> ścieżka losu -> reakcja świata w czasie
```

Symulacja pokazuje między innymi:

- moralność przed czynem i po czynie;
- zmianę ścieżki losu;
- mnożnik cen rynkowych;
- mnożnik agresji stworzeń;
- zadanie losu;
- różnicę ryzyka między scenariuszem bez czynu i z czynem;
- rekomendację NEON-a: wzmocnij, obserwuj, ostrzeż albo zaoferuj odkupienie.

Symulacja czynu nie zmienia świata. Dopiero rzeczywiste zarejestrowanie czynu przez `POST /deed` zmienia moralność gracza.

### Oś czasu admina

Admin Marcus może zobaczyć oś czasu świata:

- przeszłe pokolenia i wydarzenia;
- bieżące `t`;
- projekcje przyszłych pokoleń;
- wybrany wariant i odrzucone warianty;
- ryzyka oraz niepewność.

W UE5 służy do tego widget osi czasu Q-BRAIN w HUD admina.

## Implementacja

### Rdzeń NEON-a

Moduł `neon-core-server/qbrain4d.py` zawiera:

- budowanie osi czasu świata;
- snapshoty stanu;
- projekcje wariantów ewolucji;
- prognozy regionów, sejsmiki, migracji i pogody;
- symulację konsekwencji czynów;
- ocenę ryzyka i rekomendacje decyzji.

Endpointy API:

| Endpoint | Znaczenie |
|---|---|
| `GET /qbrain/timeline` | Oś czasu: historia, snapshoty i bieżące `t` |
| `POST /qbrain/project` | Projekcja wariantów ewolucji na N pokoleń |
| `GET /qbrain/forecast` | Prognozy regionów, sejsmiki, migracji i pogody |
| `POST /qbrain/simulate-deed` | Symulacja konsekwencji czynu gracza przed decyzją NEON-a |

`POST /evolve` korzysta z Q-BRAIN przy wyborze wariantu ewolucji. Po cyklu NEON zapisuje nowy snapshot osi czasu.

### UE5

Podsystem `UQBRAINSubsystem` w `Source/LastNeon/QBRAIN/`:

- pobiera oś czasu, projekcje i prognozy z rdzenia NEON-a;
- symuluje czyny graczy;
- udostępnia prognozę ryzyka sejsmicznego dla `USeismicSubsystem`;
- udostępnia wagi pogodowe dla `UWeatherSubsystem`;
- pomaga `UNeonWorldSubsystem` wybrać wariant lokalnej ewolucji;
- działa w trybie fallback bez serwera, używając lokalnej projekcji trendów;
- udostępnia dane osi czasu dla HUD admina.

## Granice i uczciwość modelu

Q-BRAIN 4D jest modelem przybliżonym:

- projekcje są scenariuszami, nie gwarancją przyszłości;
- niepewność rośnie wraz z horyzontem projekcji;
- model używa uproszczonych reguł ewolucji, pogody i migracji;
- historia świata może być niepełna, szczególnie dla najstarszych pokoleń;
- rzadkie wydarzenia, decyzje graczy i działania admina mogą zmienić trajektorię;
- model nie przewiduje każdego zachowania pojedynczego gracza ani stworzenia;
- wynik projekcji należy czytać razem z ryzykiem i niepewnością.

NEON powinien raportować nie tylko wybraną decyzję, lecz także powód odrzucenia innych wariantów. Dzięki temu Marcus widzi, czy decyzja wynika z danych, z ostrożności, czy z ograniczeń modelu.

## Przykład decyzji

Jeżeli wariant odważny daje najwyższy krótkoterminowy wzrost fitness, ale projekcja pięciu pokoleń pokazuje:

- wzrost przewagi lidera;
- spadek słabego gatunku poniżej bezpiecznego poziomu;
- wzrost ryzyka sejsmicznego w regionach z domami graczy;
- wysoką niestabilność regionów;

to Q-BRAIN może odrzucić ten wariant mimo dobrego pierwszego kroku. NEON wybierze wariant zrównoważony, ponieważ jego trajektoria w czasie ma lepszy bilans rozwoju i bezpieczeństwa.

To jest istota Q-BRAIN 4D: NEON nie pyta wyłącznie „co stanie się teraz?”, lecz „dokąd ta decyzja prowadzi świat w czasie?”.
