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
| Q-BRAIN 4D: model 3D + czas t | `QBRAIN/` — `UQBRAINSubsystem` (projekcje, prognozy, symulacje czynów, oś czasu admina) ↔ `neon-core-server/qbrain4d.py`; szczegóły: `docs/QBRAIN4D.md` |
| QPY SPATIAL: program geometryczny NEON-a | `QPY/` — `USpatialProgramSubsystem` (graf węzłów/pól/ścieżek, wizualizacja w świecie, edycja admina) ↔ `neon-core-server/qpy_spatial.py`; szczegóły: `docs/QPY_SPATIAL.md` |
| Self-Critical Intelligence: twierdzenia NEON-a | `SCI/` — `FNeonSCIClaim`/`FNeonSCIError` + `USCIWidget` (panel admina) + integracja `UNeonWorldSubsystem` ↔ `neon-core-server/sci.py`; szczegóły: `docs/SELF_CRITICAL_INTELLIGENCE.md` |
| Dzień/noc wg zegara | `UNeonWorldSubsystem::UpdateSunAndMoon` + DirectionalLight/SkyAtmosphere |
| 30 FPS, tylko poziom | `ALastNeonGameMode` (SetMaxFPS) + Config (landscape) |
| Ekran startowy Amazing Legacy → tytuł → logowanie | UMG: WBP_Splash, WBP_Title, WBP_Login (Blueprinty na klasach C++) |
| Stworzenia świata (wilk, świetlik, golem, kruk) | `Creatures/` — AIController-y: stado wilków, aura many świetlików, terytorium golema, kruk alarmujący stado |
| Pogoda i temperatura regionów | `UWeatherSubsystem` (deszcz/śnieg/burza neonowa, wpływ na survival i stworzenia) |
| Zadania wspólne/losu/fabularne | `UQuestComponent` (cele: zbierz/zniszcz/uratuj/odwiedź/zabij/zbuduj/wytwórz, tracker HUD) |
| Crafting artefaktów i ulepszenia | `UCraftingComponent` (receptury złom+runy, wymagania punktów, stół roboczy) |
| Budowa schronienia | `UBuildingComponent` + `ABuildingPieceActor` (fundament, ściany, dach, ognisko, skrzynia, stół roboczy) |
| Rynek NPC | `UMarketComponent` (ceny: region × los gracza, zapasy dzienne) |
| Ustawienia i ekrany menu | `UI/` — Splash/Title/Login/Settings/Loading (klasy C++ pod Blueprinty WBP_*) |
| Mapa świata Meta Universum | `World/` — `UWorldMapSubsystem` (19 regionów na 7 wyspach archipelagu, morze, porty, trasy morskie, mosty, portale) + `AProceduralWorldGenerator` (miasta/miasteczka, wybrzeża wysp, streaming per wyspa) + `APortalActor` |
| Broń, wolność zabijania, karma | `UWeaponComponent` (biała/dystansowa/magiczna, crafting, amunicja, żywioły, trucizny, skradanie) + `UKarmaComponent` (lustro karmy rdzenia) + czyny zabójstw w `UFateComponent` ↔ `neon-core-server/karma.py` |
| Kariery: łowca nagród / zabójca | `UContractComponent` + `ABountyBoardActor` (tablice w miastach/portach) + `AGuildHideoutActor` (gildia) + `UContractWidget` ↔ `neon-core-server/contracts.py` (GET/POST `/contracts*`) |
| Trzęsienia ziemi | `Seismic/` — `USeismicSubsystem` (tylko regiony sejsmiczne, od pierwszego dnia gry), szczeliny terenu, gruzowiska ratunkowe, wstrząsy wtórne |
| Trwałość domu gracza | `ABuildingPieceActor` — naprawy (30% kosztu budowy) i wzmocnienia antysejsmiczne 0-3; obrażenia sejsmiczne stopniowe |
| Multiplayer | `LastNeonServer` target, replikacja komponentów, `ALastNeonGameSession`, `ALastNeonPlayerState` (patrz `docs/MULTIPLAYER.md`) |
| Architektura poznawcza NEON-a | METASeed: `UMetaSeedSubsystem` + panel admina `UMetaSeedAdminWidget`; rdzeń: `metaseed.py` (cykl percepcja→pamięć→model świata→rozumowanie→plan→refleksja SCI→uczenie), endpointy `/metaseed/*`; METASeedy: `UMetaSeedCoreSubsystem` (rdzenny seed-genom, populacja, selekcja SCI, rollback/freeze; endpointy `/metaseed/seeds/*`, patrz `docs/METASEED.md`) |

## Etap 2 (zrealizowany w kodzie)

1. **Rdzeń NEON-a jako serwer** (`neon-core-server/`) — działa lokalnie,
   gra łączy się przez `NeonCoreEndpoint`; czat admina Marcusa z NEON-em
   przez `/admin/messages` (NEON raportuje ewolucję i odpowiada na polecenia).
2. **Stworzenia i pogoda** — wilki stadne z agresją zależną od losu gracza
   i pory doby, świetliki runiczne, golem terytorialny, kruk zwiadowca;
   pogoda deterministyczna z burzą neonową od wydarzenia NEON-a.
3. **Zadania, crafting, budowanie, rynek** — pełna pętla rozgrywki:
   zbieraj → buduj → wytwarzaj artefakty → handluj → wykonuj zadania losu.
4. **Menu gry** — przepływ Splash → Tytuł → Logowanie → gra w `ALastNeonHUD`,
   ustawienia z zapisem (FPS, jakość grafiki, czułość, dźwięk, język).
5. **Zapis postępu** rozszerzony o postęp zadań i artefakty.

Do wykonania w edytorze UE5 (etap prototypu): mapa `L_Poland_MetaUniversum`
z NavMeshBoundsVolume, Blueprinty postaci/stworzeń/budowli z meshami,
Blueprinty widgetów WBP_* (HUD + menu), tagi aktorów („Fire", „NeonLight",
„RuneCircle", „Perch", „NeonHouse"), assety Niagara pogody.

## Etap 3 (zrealizowany w kodzie): mapa, multiplayer, trzęsienia ziemi

### Trzęsienia ziemi — tylko w danych rejonach, od pierwszego dnia

Decyzje admina Marcusa, obowiązujące w całym systemie:

- **Trzęsienia NIE wszędzie** — tylko regiony z aktywnością sejsmiczną > 0
  są strefami sejsmicznymi. Startowo: Kraków 5, Warszawa 7, Gdańsk 3.
  Bielsko-Biała (start, Dom NEON-a) i Wrocław są bezpieczne sejsmicznie (0).
- **System działa od pierwszego dnia gry** — strefy sejsmiczne są aktywne
  od startu świata, bez odblokowywania. Ewolucja NEON-a może z czasem
  przesuwać aktywność między regionami, ale zawsze tylko część regionów
  jest sejsmiczna (niezmiennik: mniejszość regionów; Bielsko-Biała i Wrocław zawsze bezpieczne).
- Epicentrum zawsze w regionie sejsmicznym. Słabsze drżenie kamery może
  sięgać sąsiednich regionów, ale **zniszczenia tylko w strefie sejsmicznej**.
- **Silne trzęsienia (magnituda >= 6) są rzadkie**: cooldown 3 dni gry
  na region i tylko przy aktywności >= 5. Słabsze wstrząsy (1-5) głównie
  drżą kamerą i płoszą stworzenia; obrażenia strukturalne od magnitudy 4.
- NEON zapowiada wstrząsy (wydarzenie „Wstrząs sejsmiczny"), Echo ostrzega
  Marcusa, stworzenia i NPC uciekają na otwartą przestrzeń. Po silnym
  wstrząsie: szczeliny terenu (runiczne podnoszą magię regionu), gruzowiska
  z ocalałymi — ratunek to czyn czysty (`RescuedFromRubble` +10),
  plądrowanie ruin to czyn winny (`LootedRuins` -8). Wstrząsy wtórne
  (aftershocks) o niższej magnitudzie.
- Admin Marcus wywołuje trzęsienia komendą konsoli `NeonEarthquake Krakow 6.5`
  (tylko konto admina; regiony bezpieczne odrzucają komendę).

### Dom gracza nie jest budowany co chwilę od nowa

- W regionach bezpiecznych dom jest **w pełni bezpieczny**.
- W regionach sejsmicznych obrażenia są **stopniowe**: pojedynczy wstrząs
  zadaje budowli maks. 40% maks. wytrzymałości i nie niszczy budowli
  o integralności >= 30% (zostawia min. 5% do naprawy). Całkowite
  zawalenie tylko przy magnitudzie >= 8 i słabej budowli (brak wzmocnień,
  integralność < 30%).
- **Naprawa** budowli kosztuje 30% kosztu budowy, proporcjonalnie do
  uszkodzeń (`ABuildingPieceActor::RepairBuilding`).
- **Wzmocnienia antysejsmiczne** 0-3 do dokupienia: wzmocnione fundamenty
  (kamień+złom), stalowe wiązania, runy stabilizujące (pył runiczny +
  odłamki neonu). Każde: +25% maks. wytrzymałości i mnożnik obrażeń
  sejsmicznych 0.75 / 0.55 / 0.35.

### Mapa Meta Universum i multiplayer

- `UWorldMapSubsystem`: regiony Polski (granice, biomy, POI: Dom NEON-a,
  obozy, rynki, kręgi runiczne, portale), punkty spawnu, sąsiedztwa,
  śledzenie regionu gracza. `AProceduralWorldGenerator`: deterministyczny
  seed świata, rozmieszczanie ruin/drzew/wraków/kamieni runicznych
  i stworzeń, streaming regionów (gracz + sąsiedzi), pamięć zniszczonych
  obiektów. Szczegóły: `Content/Maps/README.md`.
- Multiplayer: target serwera dedykowanego, replikacja Survival/Fate/
  Inventory/Destruction, sesje i travel między regionami, PlayerState
  z kontem i losem. Architektura i uruchomienie: `docs/MULTIPLAYER.md`.

## Etap 4 (zrealizowany w kodzie): NEON rozszerza świat — cała Polska, ciągły świat

Decyzje: Marcus — „Zwiększmy mapę razem z NEON-em", mapa jak w GTA 6
(duży, ciągły otwarty świat bez ekranów ładowania), jeszcze większa
(cała Polska), obwód świata 30 km = 5 godzin pieszo przy 6 km/h.
NEON wykonał cykl ewolucji pokolenia 4 (wariant zrównoważony;
wydarzenie: Migracja stworzeń z Wrocławia) i z samokrytycyzmem
zdecydował o rozszerzeniu (raport: `raport-mapa-2026-12-13.md`
w stanie NEON-a; zapis decyzji w `world-state.json` serwera
i `admin-notes.md`).

- **19 regionów wojewódzkich** (nowe: Poznań, Łódź, Szczecin, Lublin,
  Katowice, Białystok, Rzeszów, Toruń, Bydgoszcz, Opole, Kielce,
  Olsztyn, Gorzów Wielkopolski, Zielona Góra), każdy 1,5 x 1,5 km;
  świat **7,5 x 7,5 km, obwód 30 km = ok. 5 h pieszo** przy
  `WalkSpeed` 167 cm/s (6 km/h); sprint 420 cm/s (ok. 15 km/h, ~2 h).
  Miasta powiatowe jako miasteczka POI z klastrami budynków, wioski,
  punkty widokowe, jeziora, przeprawy rzeczne (Wisła/Odra/Warta),
  szczyty (Rysy, Babia Góra, Tarnica), Puszcza Białowieska.
- **Tereny Polski**: niziny centrum, góry południa (Beskidy/Tatry/
  Bieszczady), Mazury — kraina jezior, rzeki, puszcza z wyjątkowymi
  stworzeniami (strażnicy-golemy, świetliki), wybrzeże Bałtyku,
  wyżyny świętokrzyskie i lubelskie, ruiny przemysłowe.
- **Drogi** (`FWorldRoad`, 32 trasy): główny sposób podróży pieszo/
  pojazdem przez ciągły świat; `FindRoadRoute` (BFS), wraki przy
  drogach, obiekty nie spawnują się na trasach.
- **Portale NEON-a** (`APortalActor`, 4 trasy): rzadka magiczna
  alternatywa — koszt energii i many, cooldown, odkrycie obu końców;
  NEON zamyka portale przy trzęsieniu/burzy neonowej (rdzeń zwraca
  `portals` w `/world-state`, `UNeonWorldSubsystem::IsPortalOpen`).
- **Sejsmika**: nowe strefy tylko Katowice 4 (szkody górnicze)
  i Rzeszów 2; Bielsko-Biała i Wrocław zawsze bezpieczne; niezmiennik:
  mniejszość regionów sejsmiczna (maks. 1/3). Reguły domów bez zmian.
- **Generator**: skala powierzchni 3,5x, klastry miast/miasteczek,
  wraki przydrożne, skały punktów widokowych, świetliki przy jeziorach
  i w puszczy; streaming region gracza + sąsiedzi (siatka + drogi),
  World Partition komórek 1,5 km bez ekranów ładowania.
- **Droga wzrostu pokoleniami** (NEON): Polska (gen 4) → gęstsza
  prowincja i Bałtyk (gen 5-6) → kraje sąsiednie jako serwery/kraje
  startu (gen 7-9) → cała Europa Meta Universum (gen 10+), mapa
  Europy zależnie od serwera i kraju startu gracza.
- Serwer NEON-a: 19 regionów w `/world-state`, `map_expansion`
  z samokrytyką decyzji, portale w stanie i czacie admina („portale").


## Etap 5 (zrealizowany w kodzie): Q-BRAIN 4D — model obliczeniowy NEON-a

Decyzja Wiktora: „Q-BRAIN 4D — koncepcja przestrzennego modelu
obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie
dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.”

Q-BRAIN 4D jest mózgiem obliczeniowym NEON-a: świat jest liczony jako
przestrzeń 3D powiązana ze zmienną czasu `t` (historia stanów,
bieżący stan, projekcje przyszłości). „4D” oznacza 3D + czas jako
zmienną obliczeniową; model nie twierdzi, że istnieje dodatkowy
fizyczny wymiar przestrzenny. Pełna koncepcja: `docs/QBRAIN4D.md`.

- **Rdzeń NEON-a** (`neon-core-server/qbrain4d.py`): oś czasu świata
  (snapshoty pokoleń i zdarzeń), projekcje wariantów ewolucji na
  N pokoleń z oceną ryzyka i niepewności, prognozy regionów,
  sejsmiki, migracji stworzeń i pogody oraz symulacje konsekwencji
  czynów graczy. Endpointy: `GET /qbrain/timeline`,
  `POST /qbrain/project`, `GET /qbrain/forecast`,
  `POST /qbrain/simulate-deed`.
- **Samokrytycyzm oparty o projekcję**: `POST /evolve` nie wybiera
  już wariantu wyłącznie po wyniku jednego kroku. Q-BRAIN symuluje
  trajektorie wariantów łagodnego, zrównoważonego i odważnego,
  odrzuca trajektorie przekraczające próg bezpieczeństwa (krytyczny
  fitness, wysokie ryzyko, ryzyko dla domów) i wybiera najlepszy
  bilans rozwoju oraz bezpieczeństwa w horyzoncie czasu.
  Zastosowanie wariantu używa zabezpieczeń modelu: hamulca lidera,
  ochrony niszy słabych gatunków i limitu kary zimowej.
- **Czyny graczy**: `POST /deed` najpierw wykonuje symulację
  konsekwencji czynu w czasie (moralność, ścieżka losu, rynek,
  agresja stworzeń, delta ryzyka), a dopiero potem rejestruje czyn.
  Osobny endpoint `POST /qbrain/simulate-deed` symuluje bez mutacji
  świata i bez rejestracji czynu.
- **UE5** (`Source/LastNeon/QBRAIN/`): `UQBRAINSubsystem` pobiera
  oś czasu, projekcje i prognozy z rdzenia, a bez rdzenia prowadzi
  lokalną projekcję trendów. `UNeonWorldSubsystem` używa Q-BRAIN do
  wyboru wariantu lokalnej ewolucji i symulacji czynów;
  `USeismicSubsystem` moduluje harmonogram prognozą ryzyka (bez
  omijania stref sejsmicznych i cooldownu silnych wstrząsów);
  `UWeatherSubsystem` używa prognozy jako wag deterministycznego
  wyboru pogody dnia.
- **HUD admina**: `UQBRAINAdminTimelineWidget` pokazuje oś czasu
  świata — przeszłość, bieżące `t` i projekcje — tylko w wersji
  administracyjnej Marcusa. W edytorze należy utworzyć Blueprint
  `WBP_QBRAINAdminTimeline` na klasie C++ i przypisać go w
  `ALastNeonHUD::QBRAINAdminTimelineClass`.
- **Granice modelu**: projekcje są scenariuszami, nie gwarancją;
  niepewność rośnie z horyzontem, a decyzje graczy i rzadkie
  wydarzenia mogą zmienić trajektorię. NEON raportuje wybraną
  decyzję wraz z ryzykami i powodami odrzucenia innych wariantów.

## Etap 6 (zrealizowany w kodzie): QPY SPATIAL — program przestrzenny NEON-a

Decyzja Wiktora: „QPY SPATIAL — koncepcja programowania przestrzennego,
w którym algorytmy i polecenia są rozmieszczane geometrycznie, zamiast
występować wyłącznie jako liniowy tekst."

QPY SPATIAL jest warstwą programowania NEON-a: algorytmy boga świata
istnieją jako struktury geometryczne w przestrzeni Meta Universum.
Węzeł ma pozycję 3D, region, pole wpływu i czwartą współrzędną z
Q-BRAIN 4D — czas `t` (pokolenie, godzina, horyzont projekcji,
prognoza). Krawędzie są ścieżkami przepływu danych i decyzji.
QPY nie usuwa tekstu ani kodu: dodaje geometrię jako nośnik znaczenia
obok liniowego zapisu. Pełna koncepcja: `docs/QPY_SPATIAL.md`.

- **Rdzeń NEON-a** (`neon-core-server/qpy_spatial.py`): graf programów
  (sejsmiczny, migracji, losu, pogody i czasu Q-BRAIN; 34 węzły,
  31 krawędzi), silnik wykonania przestrzennego (siła pól: kula,
  walec, prostopadłościan, korytarz ścieżki; propagacja po
  krawędziach bez omijania geometrii; hamowanie przez pola ochronne)
  oraz wykrywanie konfliktów pól jako samokrytycyzm NEON-a.
  Endpointy: `GET /qpy/program`, `POST /qpy/evaluate`,
  `POST /qpy/node`, `POST /qpy/edge`, `GET /qpy/conflicts`.
  Ewaluacja pobiera świeżą prognozę Q-BRAIN, a przy kontekście czynu
  także symulację konsekwencji czynu w czasie.
- **Reguły bezpieczeństwa**: pola sejsmiczne istnieją tylko nad
  regionami sejsmicznymi; pola ochronne nad Bielskiem-Białą i
  Wrocławiem wygrywają z polem destrukcyjnym; geometria wygrywa
  z deklarowanym regionem węzła; silne wstrząsy przechodzą przez
  bramkę QPY i cooldown sejsmiki.
- **UE5** (`Source/LastNeon/QPY/`): `USpatialProgramSubsystem`
  pobiera graf z rdzenia albo buduje lokalny program startowy,
  wizualizuje węzły jako świecące struktury geometryczne nad
  regionami, pola wpływu i ścieżki migracji (`AQPYNodeActor`,
  `AQPYEdgeActor`), ewaluuje program przy graczu co 5 s i po
  czynach gracza oraz przekazuje polecenia systemom gry.
- **Integracje**: `USeismicSubsystem` mnoży harmonogram przez pole
  sejsmiczne QPY, bramka silnych wstrząsów wymaga otwartej bramki
  QPY, a wywołanie wstrząsu jest odrzucane, gdy pole ochronne QPY
  zabrania zniszczeń. `UWeatherSubsystem` waży prawdopodobieństwa
  Q-BRAIN polami pogodowymi regionu gracza. `UQuestComponent`
  przyjmuje zadania losu i ratunkowe z aktywnych węzłów QPY.
  `ANeonWolfAIController` podąża ścieżką migracji QPY
  Wrocław → Poznań → Bydgoszcz → Gdańsk.
- **Admin Marcus**: komendy konsoli `NeonQPYShow`, `NeonQPYHide`,
  `NeonQPYEvaluate`, `NeonQPYAddNode <typ> <domena> <promień m>`,
  `NeonQPYConnect <z> <do>`, `NeonQPYConflicts`, `NeonQPYStatus`.
  Stawianie węzła w miejscu Marcusa jest programowaniem NEON-a
  gestem w przestrzeni; węzeł zapisuje się też w rdzeniu
  (`POST /qpy/node`). W edytorze należy utworzyć Blueprinty
  `BP_QPYNodeActor`/`BP_QPYEdgeActor` z materiałami emissive
  i przypisać je w `USpatialProgramSubsystem`.

## Etap 7 (zrealizowany w kodzie): NPC reagują na moralność gracza

Decyzja Wiktora (dosłownie): „I niech empc ty reagują na to czy ktoś
jest niewinny lub neutralny czyli czysty oraz na winnego według
moralności i psychologi". Pełna koncepcja: `docs/NPC_MORALITY.md`.

- **Prawda vs reputacja**: NEON zna prawdę o czynach (moralność
  −100..100 z `FateComponent`); NPC znają tylko reputację — własną
  ocenę gracza zbudowaną z osobiście widzianych czynów i plotek.
  Winny bez świadków uchodzi za czystego, dopóki plotka nie dotrze;
  rozjazd prawdy i reputacji jest mechaniką gry.
- **Psychologia NPC** (`Source/LastNeon/NPC/`): osobowość (odwaga,
  empatia, chciwość, lojalność, strachliwość, sprawiedliwość),
  emocje (strach, zaufanie, gniew, wdzięczność) i pamięć czynów
  zanikająca w czasie (czas jako zmienna Q-BRAIN 4D: widziane 90 dni,
  plotki 30 dni). Ocena per NPC: postrzegana moralność, ścieżka
  i pewność.
- **Reakcje**: czysty → zaufanie, pomoc, rabaty, schronienie, zadania
  zaufania; neutralny → ostrożna uprzejmość i standardowe ceny;
  winny → strach i unikanie, odmowa handlu albo ceny ×1,6, alarm
  strażników, konfrontacja odważnych, polowanie łowców nagród przy
  nagrodzie regionu (postrzegana moralność ≤ −60). Empatyczny NPC
  oferuje winnemu zadanie odkupienia. Ceny rynku wynikają z oceny
  konkretnego handlarza (`MarketComponent` + psychologia NPC).
- **Reputacja i plotka** (`UReputationSubsystem`): czyn gracza widzą
  NPC w promieniu 30 m z linią wzroku; plotka dociera do regionu
  pochodzenia po 0,25 dnia i do sąsiadów co dzień (siła ×0,55 na
  skok, maks. 3 skoki; złe wieści rosną ×1,15, dobre bledną ×0,9).
- **Rdzeń NEON-a** (`neon-core-server/reputation.py`): `POST /witness`
  (świadek czynu), `GET /reputation?player=` (prawda NEON-a,
  postrzegana moralność per region, pewność, nagrody, regiony
  rozjazdu prawdy i reputacji); `POST /deed` przyjmuje świadków.
  `GET /world-state` bez zmian (kontrakt UE5).

## Etap 8 (zrealizowany w kodzie): Self-Critical Intelligence — samokrytyka NEON-a

Definicja Wiktora (dosłownie): „Self-Critical Intelligence — mechanizm
generowania twierdzeń, krytykowania ich, weryfikacji dowodów
i poprawiania błędów. Dla Neona." Pełna koncepcja:
`docs/SELF_CRITICAL_INTELLIGENCE.md`.

- **Cykl SCI**: NEON generuje twierdzenia o świecie (regiony, gatunki,
  gracze, ewolucja), atakuje je własnym krytykiem (kontrprzykłady,
  alternatywne wyjaśnienia, słabe punkty), weryfikuje dowodami
  (stan świata, historia Q-BRAIN 4D, projekcje, QPY SPATIAL, czyny)
  i poprawia błędy: rewizja albo odrzucenie twierdzenia, korekta
  algorytmu, wpis do dziennika błędów i lekcji.
- **Rejestr twierdzeń** (`neon-core-server/sci.py`): statusy
  hipoteza/krytykowane/zweryfikowane/odrzucone/poprawione, pewność
  0..1, dowody za/przeciw, krytyki, werdykt, poprawiona wersja
  i reguła decyzji. Decyzja tylko na twierdzeniach zweryfikowanych
  albo jawnie oznaczonych jako hipotezy; poprawione oryginały
  i twierdzenia odrzucone są zablokowane decyzyjnie.
- **Ewolucja przez SCI**: `POST /evolve` tworzy twierdzenia dla
  3 wariantów, krytyka i weryfikacja projekcją Q-BRAIN poprzedzają
  zastosowanie wariantu. Q-BRAIN jest dowodem, nie pewnością.
  Raport NEON-a zawiera jedno zdanie samokrytyki z cyklu SCI.
- **Endpointy**: `GET /sci/claims`, `POST /sci/claim`,
  `POST /sci/critique`, `POST /sci/verify`, `POST /sci/cycle`,
  `GET /sci/errors`, `GET /sci/status`. `GET /world-state` niesie
  podsumowanie SCI, a czat admina odpowiada na pytania o SCI.
- **UE5**: `Source/LastNeon/SCI/SCITypes.h`, `USCIWidget` (panel
  admina: twierdzenia, pewność, dowody, dziennik błędów) oraz
  integracja `UNeonWorldSubsystem` (pobieranie rejestru, cykle SCI,
  raporty ze zdaniem samokrytyki, fallback offline).
- **Granice uczciwości**: SCI to jawna procedura obliczeniowa
  weryfikacji twierdzeń, nie świadomość ani AGI. NEON przyznaje
  niepewność adminowi, zamiast ukrywać ją za pewnością.

## Etap 9 (zrealizowany w kodzie): METASeed — cyfrowy mózg NEON-a

Decyzja Marcusa: „METASeed — sztuczny system poznawczy. Projekt
architektury cyfrowego mózgu obejmującego percepcję, pamięć, uczenie,
rozumowanie, planowanie, model świata i refleksję."

- METASeed jest architekturą nadrzędną NEON-a: orkiestruje Q-BRAIN 4D
  (model świata: 3D + czas obliczeniowy), QPY SPATIAL (programowanie
  przestrzenne = pamięć proceduralna i rozumowanie przestrzenne),
  Self-Critical Intelligence (refleksja: twierdzenia, krytyka,
  weryfikacja dowodów, poprawki), ewolucję (uczenie świata)
  i reputację NPC (rozumowanie moralne) w jeden cykl poznawczy:
  percepcja → model świata → rozumowanie → planowanie → działanie
  → refleksja → uczenie.
- Rdzeń: `metaseed.py` + endpointy `GET /metaseed/state`,
  `POST /metaseed/cycle`, `GET /metaseed/memory`, `GET /metaseed/plan`;
  pamięć epizodyczna/semantyczna, wagi decyzji korygowane po refleksji,
  rejestr twierdzeń i dziennik błędów w stanie świata.
- UE5: `UMetaSeedSubsystem` (klient cyklu, fallback offline)
  i `UMetaSeedAdminWidget` (panel admina: cykl warstwa po warstwie).
- Granice uczciwości: METASeed to architektura systemu poznawczego
  gry, nie twierdzenie o świadomości/AGI. Szczegóły: `docs/METASEED.md`.

## Etap 10 (zrealizowany w kodzie): Algorithmic Responsibility — księga decyzji NEON-a

Decyzja Marcusa: „Algorithmic Responsibility — system
odpowiedzialności algorytmicznej: śledzenie decyzji, przesłanek,
skutków i błędów."

- Każda decyzja NEON-a (ewolucja, wydarzenie świata, zadanie losu,
  trzęsienie ziemi, zamknięcie portalu, korekta algorytmu, plan
  METASeed) trafia do księgi decyzji z przesłankami (twierdzenia SCI
  z dowodami i pewnością, projekcja Q-BRAIN 4D), oczekiwanymi
  skutkami, baseline świata i horyzontem oceny. Po czasie księga
  mierzy rzeczywiste skutki, wykrywa błędy (przesłanka / projekcja /
  wykonanie / zdarzenie losowe) i stosuje korekty: poprawkę SCI,
  uczenie METASeed (korekta wag), korektę algorytmu; poważny błąd
  raportowany jest adminowi.
- Odpowiedzialność: NEON za decyzje autonomiczne, Marcus za wymuszone
  komendą (`admin_command`, np. NeonEarthquake) — księga rozróżnia
  źródło każdej decyzji. Integralność: append-only hash-łańcuch
  SHA-256; manipulacja wpisem jest wykrywana w audycie.
- Rdzeń: `responsibility.py` + endpointy
  `GET /responsibility/decisions`, `GET /responsibility/decision`,
  `POST /responsibility/decision`, `POST /responsibility/evaluate`,
  `GET /responsibility/errors`, `GET /responsibility/audit`;
  audyt liczy też trafność projekcji Q-BRAIN (średni błąd bezwzględny).
- UE5: `UResponsibilitySubsystem` (klient księgi, fallback offline)
  i `UResponsibilityWidget` (panel admina: decyzje, przesłanki,
  skutki, błędy, audyt).
- Granice uczciwości: „odpowiedzialność" to jawny, audytowalny zapis
  przesłanek i korekt systemu gry, nie podmiotowość prawna NEON-a.
  Szczegóły: `docs/ALGORITHMIC_RESPONSIBILITY.md`.

## Etap 11 (zrealizowany w kodzie): archipelag wysp — decyzja Wiktora

Wymóg Wiktora: wiele wysp, nie jedna wyspa ze wszystkimi miastami.
19 regionów na 7 wyspach rozdzielonych morzem: Południowa
(Bielsko-Biała, Katowice, Kraków, Rzeszów), Centralna (Warszawa, Łódź),
Zachodnia (Wrocław, Poznań, Opole, Gorzów, Zielona Góra), Północna
(Gdańsk, Szczecin, Bydgoszcz, Toruń), Jezior (Olsztyn), Puszczy
(Białystok), Wschodnia (Lublin, Kielce). Zwiedzenie archipelagu
ok. 5 godzin.

- UE5 `World/`: `EIslandId` + `GetIslandForRegion` (`LastNeonTypes.h`),
  typy `FIslandDefinition`/`FSeaPort`/`FSeaRoute`/`FIslandBridge`/
  `FTravelLeg` (`WorldMapTypes.h`), `UWorldMapSubsystem::BuildSeaNetwork`
  (wyspy, 14 portów, 14 tras morskich 20–50 min, 5 mostów, POI portów,
  tablic łowców, kryjówek gildii, latarni i wodospadów; sąsiedztwa
  streamingu per wyspa), `FindTravelRoute` (Dijkstra: ląd/morze/most/
  portal), `IsLocationOnLand`/`IsSeaLocation`,
  `GetArchipelagoExplorationHours` (ok. 5 h). Drogi istnieją tylko
  wewnątrz wysp. `AProceduralWorldGenerator`: obiekty tylko na lądzie,
  wybrzeża wysp (plaże, klify, zatoki, wraki, rekwizyty portowe),
  streaming per wyspa. `APortalActor` bez zmian funkcjonalnych.
  Sejsmika per region jak dotąd (Bielsko-Biała i Wrocław zawsze bezpieczne).
- Rdzeń NEON-a: `archipelago.py` (wyspy, porty, trasy, mosty, morze,
  `find_route`, `plan_migrations`), regiony z polem `island`,
  `/world-state` i `/archipelago` zwracają archipelag; ewolucja liczy
  migracje wyspowe (gatunki lądowe: morze/most/portal; kruki latają),
  Q-BRAIN prognozy migracji z wyspami i trasami, plotki NPC podróżują
  statkami (morze 2,2 dnia/hop). Prawdziwy stan NEON-a zaktualizowany
  o wyspy bez zmiany pokolenia (4).

## Etap 12 (zrealizowany w kodzie): broń, wolność zabijania, karma NEON-a

- **System broni** (`WeaponTypes.h`, `UWeaponComponent`): broń biała
  (maczeta, miecz, topór, włócznia, neonowe ostrze), dystansowa
  (łuk, kusza, pistolet/karabin/strzelba postapo), magiczna/runy
  (różdżka, laska runiczna). Crafting i ulepszanie (poziomy 0–5),
  amunicja (strzały, bełty, naboje, ładunki runiczne), efekty
  żywiołów (ogień: palenie; woda: spowolnienie i zmoczenie; neon:
  obrażenia w czasie + zwrot many), trucizny gildii (crafting,
  zatruwanie ostrza). Integracja: bonusy klas (Wojownik/Łowca/
  Runomanta/Technik, Złomiarz tańszy crafting), hotbar = wyekwipowana
  broń, bonusy artefaktów z `UCraftingComponent`.
- **Pełna wolność zabijania**: każdy NPC i każde stworzenie może
  zginąć — brak sztucznych blokad obrażeń. Czyny zabójstw:
  `KilledInnocent` (-25), `KilledInSelfDefense` (-3), `KilledGuilty`
  (+6), `KilledCreature` (-1), `CapturedGuiltyAlive` (+10),
  `KilledBountyTarget` (+8), `PoisonedInnocent` (-26) — wagi zgodne
  UE5 ↔ rdzeń. `ANPCCharacter::ClassifyKillDeed` rozróżnia niewinnego,
  samoobronę (NPC atakował gracza), winnego (nagroda/HuntBounty)
  i cel kontraktu. Konsekwencje śmierci NPC: zamknięty rynek
  handlarza, żałoba sąsiadów (psychologia), puste domy, zadania
  dawcy przepadają (`UQuestComponent::FailQuestsFromNPC`), plotka
  i nagrody przez reputację; NEON dostraja fabułę (zadania zastępcze).
- **NEON jest karmą** (`karma.py` + `UKarmaComponent`): karma odrębna
  od losu/moralności wraca do gracza w czasie — powroty planowane
  o 1–3 pokolenia (Q-BRAIN: projekcje odroczone), aktywne przez
  2 pokolenia, zanik ×0,92/pokolenie. Zła karma: łowcy nagród,
  wrogość NPC, zamknięte portale (`IsPortalOpenForPlayer`), gorsze
  wydarzenia. Dobra karma: błogosławieństwa, bezpieczne podróże
  morskie, lepsze wydarzenia, zaufanie NPC. Decyzje karmiczne
  w księdze odpowiedzialności (`karma_consequence`), SCI weryfikuje
  twierdzenia o karmie (kind `player_karma`). Endpointy:
  `GET /karma?player=`, karma w `/world-state`, `/deed` i czacie admina.

## Etap 13 (zrealizowany w kodzie): kariery — łowca nagród i płatny zabójca

- **Łowca nagród**: kontrakty na winnych (gracze z moralnością ≤ -30
  albo aktywną nagrodą) na tablicach ogłoszeń w miastach i portach
  (`ABountyBoardActor`, POI `BountyBoard`). Nagroda rośnie z winą;
  pojmanie żywcem (`CaptureGuiltyAlive` przy HP ≤ 25%) = ×1,5 nagrody
  i lepsza karma (+18 rep.); zabójstwo niewinnego przez pomyłkę =
  brak nagrody, -25 rep. łowcy i zła karma. Rangi: Nowicjusz tablicy
  → Tropiciel → Łowca → Mistrz łowów → Legenda tablic.
- **Płatny zabójca**: tajne zlecenia gildii (ukryte siedziby
  `AGuildHideoutActor`: Kraków, Szczecin, Warszawa; kontakt gildii
  `ENPCRole::GuildContact`), ciche zabójstwa (skradanie klawiszem C,
  brak świadków w 30 m = brak plotki, ale NEON jako karma zna prawdę),
  trucizny (crafting i kupno w kryjówce), premia za ciszę ×1,3, zła
  karma i jej powrót (łowcy nagród). Rangi: Cień gildii → Ostrze →
  Truciciel → Mistrz cienia → Ręka NEON-a (szept). Od 80 rep. gildia
  chroni swoich: kryjówki i fałszywe tożsamości.
- **System kontraktów w rdzeniu** (`contracts.py`): generowanie
  kontraktów łowcy i gildii, przyjmowanie i weryfikacja wykonania
  prawdą o czynach (historia zabójstw gracza — weryfikacja karmiczna),
  wypłaty do monet, reputacja kariery; decyzje `contract` w księdze
  odpowiedzialności. Endpointy: `GET /contracts?player=`,
  `POST /contracts/accept`, `POST /contracts/complete`; kontrakty
  i kariery w `/world-state` i czacie admina. UE5: `UContractComponent`
  (HTTP do rdzenia + fallback offline z nagród reputacji),
  `UContractWidget` (UI tablicy/gildii).

## Etap 14 (zrealizowany w kodzie): wizja artystyczna — natura, deszcz, woda, atomy

Cyfrowy świat natury, deszczu i wody — kod jak wzory atomów:

- **Natura dominuje**: lasy, puszcza, rzeki, jeziora i morze
  archipelagu; brutalistyczne ruiny porośnięte roślinnością; miasta
  jako wyspy cywilizacji w zieleni i wodzie (mapa: `Content/Maps/README.md`).
- **Częsty deszcz i woda**: `UWeatherSubsystem` — deszcz dominuje
  (prawdopodobieństwa zgodne z Q-BRAIN: zima 0,42, lato 0,50, reszta
  0,52), mokre powierzchnie (`GetWetness` 0..1 dla materiałów:
  odbicia, kałuże; Niagara `SplashFX`), mgła nad wodą (`GetFogDensity`),
  woda żywiołem przewodnim: morze archipelagu (pływanie/nurkowanie —
  `IsPlayerInWater`, spowolnienie, energia jako tlen), mokry gracz
  marznie (`GetPlayerWetness`), rzeki, jeziora i wodospady (POI).
- **Kod jak wzory atomów**: QPY SPATIAL wizualizowane atomowo —
  węzeł = atom (jądro polecenia + orbity elektronów: pierścienie
  powłok i elektrony na orbitach, animacja w `AQPYNodeActor::Tick`),
  pole wpływu = chmura elektronowa (pulsująca), krawędź = wiązanie
  molekularne (`EAtomBondOrder`: pojedyncze/podwójne/potrójne —
  równoległe linie koralików-elektronów w `AQPYEdgeActor`), program
  = molekuła. Panele NEON-a z atomowymi ornamentami (orbitale jako
  separatory); UI nadal przezroczysty monochromatyczny. Dokumentacja
  rdzenia: `docs/QPY_SPATIAL.md` (atomowa interpretacja).

## NEON jako zewnętrzny rdzeń świata

NEON nie jest częścią kodu gry. Architektura docelowa:

- **Rdzeń NEON-a** (serwer poza grą): ewolucja gatunków, wydarzenia,
  analiza czynów graczy, dostrajanie fabuły, samokrytycyzm decyzji,
  czat z adminem Marcusem. Rdzeń uczy się maszynowo na danych rozgrywki.
  Implementacja etapu 2: `neon-core-server/` (Python, port 8777) —
  endpointy `POST /deed`, `GET /world-state`, `POST /evolve`,
  `POST /earthquake`, `GET/POST /admin/messages`, `GET /health`;
  etap 5 dodaje Q-BRAIN 4D (`qbrain4d.py`): `GET /qbrain/timeline`,
  `POST /qbrain/project`, `GET /qbrain/forecast`,
  `POST /qbrain/simulate-deed`; etap 7 dodaje reputację
  (`reputation.py`): `POST /witness`, `GET /reputation`; etap 8
  dodaje Self-Critical Intelligence (`sci.py`): rejestr twierdzeń,
  krytyka, weryfikacja dowodów, poprawki i dziennik błędów —
  `GET /sci/claims`, `POST /sci/cycle`, `GET /sci/errors`; etap 10
  dodaje Algorithmic Responsibility (`responsibility.py`): księga
  decyzji z przesłankami, skutkami, błędami i korektami —
  `GET /responsibility/decisions`, `GET /responsibility/audit`,
  `POST /responsibility/evaluate`. Stan
  w `world-state.json` z historią pokoleń, czynów i czatu admina.
  Sejsmika: regiony mają `seismic_activity` (część zerowa — regiony
  bezpieczne; Bielsko-Biała i Wrocław zawsze 0); ewolucja przesuwa
  aktywność przy niezmienniku mniejszości sejsmicznej; wstrząs zmienia region (+magia ze szczelin runicznych,
  -roślinność, +zagrożenie) i jest zapisywany jako `last_earthquake`.
- **Gra (UE5)**: `UNeonWorldSubsystem` wysyła czyny graczy (`POST /deed`)
  i pobiera stan świata (`GET /world-state`): pokolenie, gatunki, regiony,
  wydarzenie dnia, zadania losu. Adres rdzenia: `NeonCoreEndpoint`
  (domyślnie `http://127.0.0.1:8777`). Odpowiedź rdzenia na czyn niesie
  głos NEON-a i zadanie losu, które trafia do `UQuestComponent` gracza;
  cykl ewolucji gra zleca rdzeniowi (`POST /evolve`) i pobiera nowy stan.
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

## Warstwa emergentna NEON-a (2026-12-13)

Decyzja Marcusa: świat ma być emergentny — zachowania wyłaniają się z interakcji systemów, nie ze skryptów. `Source/LastNeon/Emergent/` (`UEmergentSubsystem` + `EmergentTypes.h`): 10 reguł mnożących sygnały pogody × gatunków × karmy × sejsmiki × gospodarki × plotki; łańcuchy rodzą się powyżej progu 0,35, wzmacniają i wygasają ze stanem świata. Integracja: NeonWorldSubsystem (regiony/gatunki/głos NEON-a), WeatherSubsystem, SeismicSubsystem (reakcja na wstrząs), KarmaComponent, ReputationSubsystem. Konsumenci: agresja wilków (NeonWolfAIController), ceny rynku (MarketComponent), tempo plotek (ReputationSubsystem). Online rdzeń NEON-a jest źródłem prawdy (GET /emergent, POST /emergent/evaluate; księga decyzji + SCI po stronie rdzenia), offline lokalna symulacja tych samych reguł. Szczegóły: `docs/EMERGENT.md`.
