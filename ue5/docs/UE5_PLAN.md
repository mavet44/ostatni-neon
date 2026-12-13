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
| Mapa świata Meta Universum | `World/` — `UWorldMapSubsystem` (19 regionów Polski, ciągły świat 7,5x7,5 km, drogi, portale) + `AProceduralWorldGenerator` (miasta/miasteczka, streaming) + `APortalActor` |
| Trzęsienia ziemi | `Seismic/` — `USeismicSubsystem` (tylko regiony sejsmiczne, od pierwszego dnia gry), szczeliny terenu, gruzowiska ratunkowe, wstrząsy wtórne |
| Trwałość domu gracza | `ABuildingPieceActor` — naprawy (30% kosztu budowy) i wzmocnienia antysejsmiczne 0-3; obrażenia sejsmiczne stopniowe |
| Multiplayer | `LastNeonServer` target, replikacja komponentów, `ALastNeonGameSession`, `ALastNeonPlayerState` (patrz `docs/MULTIPLAYER.md`) |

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


## NEON jako zewnętrzny rdzeń świata

NEON nie jest częścią kodu gry. Architektura docelowa:

- **Rdzeń NEON-a** (serwer poza grą): ewolucja gatunków, wydarzenia,
  analiza czynów graczy, dostrajanie fabuły, samokrytycyzm decyzji,
  czat z adminem Marcusem. Rdzeń uczy się maszynowo na danych rozgrywki.
  Implementacja etapu 2: `neon-core-server/` (Python, port 8777) —
  endpointy `POST /deed`, `GET /world-state`, `POST /evolve`,
  `POST /earthquake`, `GET/POST /admin/messages`, `GET /health`; stan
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
