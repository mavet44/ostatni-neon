# QPY SPATIAL — programowanie przestrzenne NEON-a

## Definicja

> QPY SPATIAL — koncepcja programowania przestrzennego, w którym algorytmy i polecenia są rozmieszczane geometrycznie, zamiast występować wyłącznie jako liniowy tekst.

QPY SPATIAL jest warstwą programowania NEON-a w grze **Last Neon**. NEON nadal posiada kod i reguły zapisane w systemach gry, ale jego program świata istnieje również jako geometria: węzły poleceń mają pozycje w Meta Universum, pola wpływu obejmują fragmenty mapy, a krawędzie prowadzą sygnały i decyzje przez przestrzeń.

Program QPY nie jest więc wyłącznie listą instrukcji wykonywanych od pierwszej do ostatniej. Jego znaczenie wynika z:

- położenia węzła;
- regionu, w którym węzeł działa;
- promienia i kształtu pola wpływu;
- odległości między węzłami;
- przecięć pól;
- ścieżek prowadzących przez świat;
- czasu aktywacji pochodzącego z Q-BRAIN 4D.

## QPY SPATIAL a programowanie liniowe

Programowanie liniowe zapisuje algorytm jako tekst: instrukcja po instrukcji, warunek po warunku. Jest precyzyjne i łatwe do wersjonowania, ale położenie reguły w świecie trzeba w nim opisywać osobnymi danymi.

QPY SPATIAL dodaje geometrię jako nośnik znaczenia:

| Programowanie liniowe | QPY SPATIAL |
|---|---|
| Instrukcja znajduje się w linii tekstu | Węzeł znajduje się w punkcie świata |
| Warunek jest wyrażeniem logicznym | Warunek może wynikać z pola, regionu, odległości i czasu |
| Przepływ sterowania jest kolejnością wywołań | Przepływ prowadzi po krawędziach i ścieżkach w przestrzeni |
| Zasięg reguły opisuje parametr | Zasięg reguły jest widocznym polem wpływu |
| Konflikt reguł trzeba wykryć analizą kodu | Konflikt może być przecięciem pól o sprzecznych poleceniach |
| Ścieżka migracji jest listą współrzędnych | Ścieżka jest geometrią programu i trasą stworzeń |

QPY **nie usuwa tekstu**. Kod C++, Python i konfiguracje nadal implementują silnik wykonania oraz reguły bezpieczeństwa. QPY zmienia sposób reprezentowania programu NEON-a: algorytm ma postać grafu przestrzennego, który można zobaczyć na mapie, edytować gestem w świecie i wykonywać na podstawie geometrii.

## Elementy programu przestrzennego

### Węzeł polecenia

Węzeł jest geometrycznym odpowiednikiem instrukcji, sensora, reguły, bramki albo akcji. Każdy węzeł zawiera:

- unikalny identyfikator;
- program, do którego należy;
- typ: sensor, reguła, akcja, ścieżka, bramka, pamięć, prognoza albo zadanie;
- domenę: sejsmika, migracja, los, pogoda, ewolucja, portal lub administracja;
- pozycję 3D w świecie Meta Universum;
- region;
- promień pola wpływu;
- kształt pola: kula, walec, prostopadłościan albo korytarz ścieżki;
- priorytet;
- parametry polecenia;
- warunek aktywacji;
- okno czasu z Q-BRAIN 4D;
- źródło: NEON albo admin Marcus.

Pozycja węzła nie jest dekoracją. Sensor sejsmiczny nad Krakowem działa inaczej niż ten sam typ węzła nad bezpiecznym Wrocławiem, ponieważ geometria łączy go z innym regionem, innym polem i innymi regułami bezpieczeństwa.

### Krawędź

Krawędź łączy węzły i przenosi:

- dane;
- sygnał decyzyjny;
- wyzwolenie akcji;
- wzmocnienie;
- hamowanie;
- wymóg wcześniejszego warunku;
- trasę migracji.

Krawędź może mieć punkty pośrednie w świecie. W migracji wilków krawędź jest nie tylko strzałką grafu, lecz także korytarzem przestrzennym, którym stado może podążać przez regiony.

### Pole wpływu

Pole wpływu określa, gdzie reguła działa. Siła pola maleje wraz z odległością od węzła. Dwa pola mogą:

- wzmacniać się;
- działać niezależnie;
- ograniczać się nawzajem;
- wejść w konflikt;
- zostać rozstrzygnięte przez priorytet;
- zostać zatrzymane przez regułę bezpieczeństwa NEON-a.

Pole sejsmiczne nad regionem sejsmicznym może zwiększać ryzyko wstrząsu. Pole ochronne nad Bielskiem-Białą i Wrocławiem hamuje niszczące polecenia sejsmiczne, ponieważ te regiony są zawsze bezpieczne.

## Atomowa interpretacja QPY — kod jak wzory atomów

Wizja artystyczna Wiktora: cyfrowy świat natury, deszczu i wody,
w którym kod NEON-a wygląda jak wzory atomów. Program QPY jest
**molekułą**, a jego elementy mają atomowe odpowiedniki:

| Element QPY | Atomowy odpowiednik | Wizualizacja w UE5 |
|---|---|---|
| Program QPY | molekuła | siatka molekularna atomów i wiązań nad światem |
| Węzeł polecenia | atom | jądro (typ polecenia) + orbity elektronów (`AQPYNodeActor`) |
| Pole wpływu | chmura elektronowa | półprzezroczysta, pulsująca bryła pola (`FieldMesh`) |
| Krawędź | wiązanie molekularne | równoległe linie koralików-elektronów (`AQPYEdgeActor`) |
| Sygnał na krawędzi | elektron wiązania | koraliki płynące do węzła docelowego |

- **Węzeł = atom**: jądro pokazuje typ polecenia (bramka, pole
  ochronne, reguła...), a wokół niego krążą elektrony na powłokach
  (`FQPYAtomVisual`: 1–3 powłoki, elektrony na powłoce, promień
  i prędkość orbit). Każda powłoka ma własną płaszczyznę orbity —
  jak klasyczny wzór atomu.
- **Pole wpływu = chmura elektronowa**: zasięg reguły jest chmurą
  prawdopodobieństwa atomu — miękka, półprzezroczysta, lekko pulsująca.
  Siła pola maleje z odległością od jądra, jak gęstość chmury.
- **Krawędź = wiązanie molekularne**: rząd wiązania zależy od typu
  krawędzi (`EAtomBondOrder` / `GetBondOrderForEdgeType`):
  - **pojedyncze** — przepływ danych, ścieżka, hamowanie;
  - **podwójne** — przepływ decyzji, wzmocnienie;
  - **potrójne** — wyzwolenie, wymaganie.
  Wiązanie potrójne jest „najsilniejsze": warunek konieczny albo
  wyzwalacz, bez którego molekuła programu się rozpada.
- **Program = molekuła**: graf QPY czyta się jak wzór strukturalny
  związku chemicznego — atomy-reguły połączone wiązaniami przepływu.
  Konflikty pól są jak niestabilne konfiguracje elektronowe: NEON
  rozwiązuje je priorytetem i regułami bezpieczeństwa (pola ochronne
  nad Bielskiem-Białą i Wrocławiem stabilizują molekułę sejsmiczną).
- **Panele NEON-a**: panele admina (QPY, METASeed, kontrakty) używają
  atomowych ornamentów — orbitali jako separatorów i siatek
  molekularnych — przy zachowaniu przezroczystego, monochromatycznego
  interfejsu (decyzja Wiktora). Świat gry pozostaje kolorowy: atomy
  QPY świecą nad deszczowym archipelagiem natury i wody.

Atomowa interpretacja jest warstwą wizualną i pojęciową: nie zmienia
semantyki wykonania QPY (ewaluacja przestrzenna, propagacja,
rozstrzyganie konfliktów), tylko sposób, w jaki kod NEON-a jest
widziany w świecie.

## Wykonanie przez geometrię

Silnik QPY wykonuje program w czterech krokach.

### 1. Ewaluacja przestrzenna

Dla pozycji, regionu i czasu silnik sprawdza:

- czy punkt znajduje się w polu węzła;
- jak silne jest pole w tym punkcie;
- czy punkt leży w korytarzu ścieżki;
- czy region spełnia warunek węzła;
- czy okno czasu Q-BRAIN jest aktywne;
- czy prognoza Q-BRAIN przekracza próg węzła.

### 2. Propagacja po krawędziach

Aktywny sensor może wysłać sygnał do bramki, bramka do reguły, a reguła do akcji. Sygnał może zostać wzmocniony, osłabiony albo zatrzymany. Krawędź hamująca pozwala polu ochronnemu zatrzymać polecenie niebezpieczne.

### 3. Rozstrzyganie konfliktów

Jeżeli dwa pola wydają sprzeczne polecenia dla tego samego systemu, NEON wykonuje samokrytycyzm:

1. wykrywa przecięcie pól;
2. porównuje priorytety i siłę pól;
3. sprawdza reguły bezpieczeństwa;
4. wybiera polecenie dopuszczalne;
5. zapisuje konflikt i rekomendację.

Reguły bezpieczeństwa świata mają pierwszeństwo przed priorytetem węzła. W szczególności żadne pole QPY nie może wywołać niszczącego trzęsienia w regionie bezpiecznym.

### 4. Polecenia dla systemów gry

Wynikiem wykonania są polecenia dla istniejących systemów:

- `SeismicSubsystem` otrzymuje mnożnik ryzyka i zakaz zniszczeń poza strefą;
- `WeatherSubsystem` otrzymuje wagi pogody i ewentualne wymuszenie burzy;
- AI stworzeń otrzymuje trasy migracji i pola aktywności;
- `QuestComponent` otrzymuje zadania losu i ratunkowe;
- `NeonWorldSubsystem` otrzymuje decyzje ewolucyjne i portalowe.

## Q-BRAIN 4D jako czwarta współrzędna węzłów

Q-BRAIN 4D dostarcza QPY zmienną czasu `t`. Węzeł QPY ma więc współrzędne:

```text
(x, y, z, t)
```

Współrzędne `x`, `y`, `z` opisują miejsce w świecie. `t` opisuje czas obliczeniowy modelu: pokolenie, rzeczywistą datę i godzinę, historię stanu oraz horyzont projekcji. Zgodnie z definicją Q-BRAIN 4D czas jest zmienną obliczeniową, a nie dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.

Dzięki temu węzeł może:

- działać tylko nocą;
- aktywować się od określonego pokolenia;
- reagować na prognozę ryzyka z kolejnych pokoleń;
- porównywać bieżący stan z historią;
- symulować konsekwencje czynu przed wydaniem polecenia;
- wygasać po wydarzeniu świata.

QPY odpowiada na pytanie **„gdzie i jak program działa?”**. Q-BRAIN odpowiada na pytanie **„kiedy działa i dokąd prowadzi w czasie?”**.

## Programy startowe NEON-a

### Program sejsmiczny

Sensory i pola sejsmiczne znajdują się nad Krakowem, Warszawą, Gdańskiem, Katowicami i Rzeszowem. Bramka silnych wstrząsów przy Domu NEON-a pilnuje rzadkości silnych trzęsień i cooldownu. Pola ochronne nad Bielskiem-Białą i Wrocławiem hamują niszczące polecenia.

Po silnym wstrząsie węzeł ratunkowy przy Domu NEON-a propaguje zadanie ratowania ocalałych do graczy w regionie sejsmicznym. Ratunek pozostaje czynem czystym, a plądrowanie ruin czynem winnym.

### Program migracji stworzeń

Migracja wilków jest ścieżką geometryczną z Wrocławia przez Poznań i Bydgoszcz ku Gdańskowi. Kruki runiczne mają ścieżkę zwiadowczą przez Mazury ku Puszczy Białowieskiej. Świetliki otrzymują pola magii nad jeziorami i puszczą, a golemy pole terytorium strażników puszczy.

AI nie otrzymuje wyłącznie nazwy regionu docelowego. Otrzymuje punkty ścieżki w świecie i może podążać korytarzem programu.

### Program losu

Przy Domu NEON-a znajduje się struktura węzłów losu:

```text
sensor czynów
    -> ścieżka czysta
    -> ścieżka neutralna
    -> ścieżka winna / odkupienie
    -> bramka zadania losu
```

Czyn gracza wchodzi do sensora, Q-BRAIN symuluje konsekwencje w czasie, a bramka wybiera zadanie zgodne ze ścieżką losu. Geometria przy Domu NEON-a jest widoczną reprezentacją tego programu dla admina.

### Program pogody

Pola pogody obejmują wybrzeże, góry, doliny rzek i pojezierze. Węzeł prognozy Q-BRAIN zasila bramkę pogody. Burza neonowa może zostać wzmocniona nad Gdańskiem, śnieg nad górami, a deszcz nad dolinami rzek. Wydarzenie NEON-a nadal ma pierwszeństwo przed zwykłymi wagami.

### Program czasu Q-BRAIN

Węzły osi czasu, projekcji i decyzji przy Domu NEON-a łączą QPY z Q-BRAIN. Projekcja może zasilić program sejsmiczny, pogodowy, migracyjny i losu. Decyzja NEON-a jest więc wykonywana przez geometrię, ale oceniana w czasie.

## Edycja przestrzenna przez admina

Marcus jako admin może programować NEON-a gestem w przestrzeni:

- postawić węzeł w miejscu, w którym stoi (`NeonQPYAddNode`);
- połączyć węzły krawędzią (`NeonQPYConnect`);
- zobaczyć konflikty pól (`NeonQPYConflicts`);
- wykonać program w bieżącym miejscu (`NeonQPYEvaluate`);
- pokazać albo ukryć wizualizację programu (`NeonQPYShow` / `NeonQPYHide`).

Przesuwanie i usuwanie węzłów oraz edycja promienia pola w edytorze świata są kolejnym krokiem narzędzi admina; rdzeń QPY już waliduje geometrię, unikalność id i konflikty po każdej zmianie.

W UE5 węzły są świecącymi strukturami geometrycznymi, pola są półprzezroczystymi bryłami, a krawędzie i ścieżki migracji są liniami prowadzącymi przez świat. Gracze widzą struktury NEON-a jako zjawiska neonowej magii świata; etykiety węzłów i edycja programu są dostępne tylko adminowi Marcusowi.

## API rdzenia NEON-a

Rdzeń NEON-a udostępnia:

| Endpoint | Znaczenie |
|---|---|
| `GET /qpy/program` | Pełny graf programów przestrzennych |
| `POST /qpy/evaluate` | Wykonanie programu dla pozycji, regionu i czasu |
| `POST /qpy/node` | Dodanie węzła przez admina |
| `POST /qpy/edge` | Dodanie krawędzi przez admina |
| `GET /qpy/conflicts` | Konflikty pól i rekomendacje NEON-a |

Współrzędne API są wyrażone w metrach względem środka świata. UE5 przelicza je na centymetry. Świat ma 7,5 × 7,5 km, więc współrzędne poziome mieszczą się w zakresie od −3750 m do 3750 m.

## Granice i bezpieczeństwo

QPY SPATIAL jest modelem programowania świata gry, a nie twierdzeniem o fizycznej naturze rzeczywistości. Jego geometria opisuje reguły Last Neon.

Silnik QPY stosuje ograniczenia:

- węzły muszą mieścić się w świecie;
- region węzła musi zgadzać się z jego geometrią albo zostać wyprowadzony z pozycji;
- pola niszczące nie mogą działać w regionach bezpiecznych;
- cykle decyzyjne bez bramki czasowej są konfliktami;
- akcja bez źródła sygnału jest ostrzeżeniem;
- sprzeczne polecenia wymagają rozstrzygnięcia;
- admin może edytować program, ale reguły bezpieczeństwa świata nadal obowiązują.

Dzięki temu NEON programuje świat przestrzennie, lecz nie traci samokrytycyzmu ani odpowiedzialności przed Marcusem.
