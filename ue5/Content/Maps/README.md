# Mapy Last Neon — Meta Universum

## Mapa: `L_Poland_MetaUniversum` — archipelag wysp (decyzja Wiktora)

Decyzja Wiktora: **wiele wysp, nie jedna wyspa ze wszystkimi
miastami** — 19 regionów Polski leży na **7 wyspach rozdzielonych
morzem**. Miasta są wyspami cywilizacji w zieleni i wodzie: natura
dominuje (lasy, puszcza, rzeki, jeziora, morze archipelagu),
brutalistyczne ruiny porasta roślinność, a deszcz jest najczęstszą
pogodą świata (mokre powierzchnie, mgła nad wodą). World Partition
strumieniuje komórki **per wyspa**; morze jest otwartą wodą bez
ekranów ładowania — podróże między wyspami odbywają się statkami
z portów, mostami i portalami NEON-a.

### Układ wysp archipelagu

| Wyspa | Regiony | Charakter |
|---|---|---|
| **Wyspa Południowa** | Bielsko-Biała, Katowice, Kraków, Rzeszów | Góry: Beskidy, Tatry, Bieszczady; klify i wodospady |
| **Wyspa Centralna** | Warszawa, Łódź | Neonowe serce archipelagu, niziny i ruiny przemysłowe |
| **Wyspa Zachodnia** | Wrocław, Poznań, Opole, Gorzów, Zielona Góra | Dolina Odry i Warty, lasy lubuskie |
| **Wyspa Północna** | Gdańsk, Szczecin, Bydgoszcz, Toruń | Wybrzeże Bałtyku: porty, klify, latarnie morskie |
| **Wyspa Jezior** | Olsztyn (Mazury) | Kraina jezior i zatok; magia wody |
| **Wyspa Puszczy** | Białystok | Puszcza Białowieska od brzegu do brzegu |
| **Wyspa Wschodnia** | Lublin, Kielce | Wyżyny lubelskie i świętokrzyskie |

Morze Meta Universum oddziela wyspy cieśninami. Regiony śródlądowe
wysp (Katowice, Łódź, Kielce) nie mają własnego wybrzeża; pozostałe
mają plaże, klify, zatoki i wraki statków przy brzegu. Kod:
`EIslandId`, `FIslandDefinition`, `UWorldMapSubsystem::BuildSeaNetwork`
i rdzeń NEON-a (`archipelago.py`, pole `island` regionu).

### Skala świata: zwiedzenie archipelagu ok. 5 godzin

- Świat: **7,5 × 7,5 km** (siatka 5 × 5 komórek po 1,5 km),
  obwód ok. **30 km**.
- Zwiedzenie całego archipelagu (wszystkie wyspy, porty i regiony,
  drogami wysp, statkami i mostami, z postojami) zajmuje **ok. 5 godzin**
  — kod: `UWorldMapSubsystem::GetArchipelagoExplorationHours()` i rdzeń
  NEON-a (`exploration_hours` w `/archipelago`).
- Prędkość chodzenia postaci: ok. **6 km/h** (167 cm/s,
  `ALastNeonCharacter::WalkSpeed`); sprint ok. 15 km/h (420 cm/s).
- `UWorldMapSubsystem::FindTravelRoute` wyznacza pełną trasę podróży
  (ląd/morze/most/portal) z czasem każdego odcinka.

### Układ regionów

19 regionów (wszystkie miasta wojewódzkie), każdy 150000 × 150000 cm
(1,5 km). Osie: `+X` = północ, `+Y` = wschód. Siatka (wiersze N→S):

```
północ:  Szczecin      Bydgoszcz     Gdańsk        Olsztyn       Białystok
         Gorzów Wlkp.  Poznań        Toruń         Warszawa      (dzicz)
         Zielona Góra  Wrocław       Łódź          Kielce        Lublin
         (dzicz)       Opole         Katowice      Kraków        Rzeszów
południe:(góry)        (góry)        Bielsko-Biała (góry)        (góry)
```

Komórki bez regionu to **morze archipelagu** (cieśniny między wyspami)
i dzicz buforowa wysp. `IsLocationOnLand` rozstrzyga ląd/morze z granic
wysp (`FIslandDefinition::LandBounds`); na morzu gracz pływa i nurkuje
(mokry gracz marznie — `WeatherSubsystem`), a obiekty proceduralne
spawnują się tylko na lądzie. Definicje regionów (granice, biomy, POI,
spawny, sąsiedztwa wyspowe, drogi wysp, porty, trasy morskie, mosty,
portale) są w kodzie: `Source/LastNeon/World/WorldMapSubsystem.cpp`.

### Tereny Polski (biomy)

- **Niziny** centrum i wschodu (Łódź — ruiny przemysłowe, Opole,
  wyżyny lubelskie i świętokrzyskie),
- **góry południa**: Beskidy i Tatry (Bielsko-Biała: Rysy, Babia Góra),
  Bieszczady (Rzeszów: Tarnica),
- **Mazury — kraina jezior** (Olsztyn: Ukiel, Giżycko, Ełk; magia 4),
- **rzeki**: Wisła (Kraków → Warszawa → Toruń → Gdańsk), Odra
  (Wrocław, Szczecin), Warta (Poznań, Gorzów) — przeprawy i mosty
  jako POI `RiverCrossing`,
- **Puszcza Białowieska** (Białystok): prastary las, roślinność 5,
  strażnicy-golemy i wyjątkowe stworzenia puszczy,
- **wybrzeże Bałtyku** (Gdańsk, Szczecin, Świnoujście),
- **ruiny przemysłowe** Śląska i Łodzi.

### Regiony, poziomy i sejsmika

**Trzęsienia ziemi tylko w regionach sejsmicznych** (decyzja admina).
Strefy: Kraków 5, Warszawa 7, Gdańsk 3, **Katowice 4** (szkody
górnicze), **Rzeszów 2** (pogórze). **Bielsko-Biała i Wrocław zawsze
bezpieczne (0)** — NEON nigdy nie budzi tam sejsmiki. Zawsze tylko
mniejszość regionów jest sejsmiczna (maks. 1/3); żywy stan pochodzi
z `UNeonWorldSubsystem`/rdzenia NEON-a.

| Region | Biom | Neon/Magia/Zagr./Rośl. (start) | Sejsmika | Miasteczka powiatowe (POI Town) |
|---|---|---|---|---|
| Bielsko-Biała | Góry | 2/2/1/3 | **0 bezpieczny** | Żywiec, Cieszyn, Pszczyna; Dom NEON-a |
| Kraków | Ruiny miasta | 3/2/3/1 | **5** | Tarnów, Nowy Sącz, Zakopane |
| Wrocław | Dolina Odry | 2/1/2/0 | **0 bezpieczny** | Legnica, Wałbrzych, Jelenia Góra |
| Warszawa | Neonowe pustkowie | 4/3/4/1 | **7** | Płock, Radom, Siedlce, Ostrołęka |
| Gdańsk | Wybrzeże | 3/4/3/1 | **3** | Gdynia, Słupsk, Tczew |
| Poznań | Dolina Warty | 3/2/3/3 | 0 | Kalisz, Konin, Leszno, Gniezno |
| Łódź | Ruiny przemysłowe | 4/2/4/0 | 0 | Piotrków Tryb., Skierniewice, Sieradz |
| Szczecin | Wybrzeże | 3/3/3/2 | 0 | Koszalin, Stargard, Świnoujście |
| Lublin | Wyżyny | 2/3/2/3 | 0 | Zamość, Chełm, Biała Podlaska |
| Katowice | Ruiny przemysłowe | 4/1/4/0 | **4** | Gliwice, Zabrze, Bytom, Rybnik, Częstochowa, Sosnowiec |
| Białystok | Puszcza | 1/3/2/5 | 0 | Suwałki, Łomża; Puszcza Białowieska |
| Rzeszów | Góry (Bieszczady) | 2/2/2/3 | **2** | Przemyśl, Krosno, Tarnobrzeg |
| Toruń | Dolina Wisły | 2/3/2/2 | 0 | Włocławek, Grudziądz |
| Bydgoszcz | Las (Brda) | 3/2/3/2 | 0 | Inowrocław, Piła |
| Opole | Niziny | 2/1/2/2 | 0 | Nysa, Kędzierzyn-Koźle |
| Kielce | Wyżyny | 2/3/3/3 | 0 | Sandomierz, Ostrowiec Św., Starachowice |
| Olsztyn | Pojezierze (Mazury) | 2/4/2/4 | 0 | Elbląg, Ełk, Giżycko |
| Gorzów Wielkopolski | Las | 2/2/2/3 | 0 | Żary |
| Zielona Góra | Las | 2/2/2/4 | 0 | Nowa Sól, Żagań |

Każdy region: obóz ocalałych z rynkiem przy mieście, centrum miasta
(POI `City_*`, gęsty klaster budynków), miasteczka powiatowe i wioska
(mniejsze klastry), punkt startowy, punkty widokowe i lokacje
specjalne (kręgi runiczne, anomalie, jeziora, szczyty, przeprawy).

### Podróże: drogi wysp, porty i statki, mosty, portale

- **Drogi wysp** (`FWorldRoad`): autostrady (A1, A2, A4, S3), drogi
  regionalne i szlaki górskie łączą regiony **wewnątrz wyspy**.
  Dawne połączenia między wyspami stały się trasami morskimi/mostami.
  `FindRoadRoute` (BFS) wyznacza trasę lądową; `FindTravelRoute`
  pełną trasę archipelagu (Dijkstra po czasie podróży).
- **Porty** (14, dwa na wyspę — główny i pomocniczy): Port Wawelski
  (Kraków), Przystań Beskidzka (Bielsko-Biała), Port Praski (Warszawa),
  Przystań Fabryczna (Łódź), Port Odrzański (Wrocław), Przystań
  Maltańska (Poznań), Port Bałtycki (Gdańsk), Port Szczeciński,
  Port Mazurski (Olsztyn), Przystań Giżycka, Przystań Puszczańska
  (Białystok), Przystań Suwalska, Port Lubelski, Przystań
  Sandomierska (Kielce). Przy głównych portach stoją **tablice
  ogłoszeń łowców nagród** (`ABountyBoardActor`); kryjówki gildii
  zabójców ukrywają się w Krakowie, Szczecinie i Warszawie
  (`AGuildHideoutActor`), latarnie morskie strzegą Gdańska, Szczecina
  i Mazur.
- **Trasy morskie** (14, statki portowe 20–50 min): m.in. Szlak
  Wiślany Południe–Centrum (Kraków–Warszawa, 35 min), Szlak Zalewowy
  (Gdańsk–Olsztyn, 20 min), Szlak Bałtycki Zachód–Wschód
  (Szczecin–Gdańsk, 50 min). Łódź gracza płynie wolniej; pływanie
  wpław jest możliwe, ale zimne i męczące.
- **Mosty** (5) między bliskimi wyspami: Kujawski (Poznań–Toruń),
  Świętokrzyski (Łódź–Kielce), Małopolski (Kraków–Kielce), Zalewowy
  (Gdańsk–Olsztyn), Warmiński (Warszawa–Olsztyn) — 7–12 min przejścia.
- **Portale NEON-a** (`APortalActor`, 4 trasy, bez zmian funkcjonalnych):
  Bielsko-Biała ↔ Warszawa, Gdańsk ↔ Kraków, Poznań ↔ Lublin,
  Szczecin ↔ Olsztyn. Rzadka alternatywa: koszt 30 energii + 20 many,
  cooldown 120 s, wymaga odkrycia obu końców. NEON zamyka portale przy
  trzęsieniu/burzy oraz przed graczem ze złą karmą (`IsPortalOpenForPlayer`).
- **Stworzenia**: gatunki lądowe migrują między wyspami tylko trasą
  morską, mostem albo portalem; kruki runiczne latają nad morzem
  (rdzeń: `archipelago.plan_migrations`, Q-BRAIN prognozy z wyspami).
  Plotki NPC podróżują statkami wolniej niż drogami (morze 2,2 dnia,
  most 1,2 dnia, ląd 1,0 dnia na hop).

### Droga wzrostu świata (NEON, pokoleniami)

1. **Pokolenie 4 (teraz):** Polska wojewódzka — 19 regionów, 7,5×7,5 km.
2. **Pokolenia 5–6:** gęstsza prowincja (więcej wiosek i miasteczek
   powiatowych), wyspy Bałtyku, doliny rzek jako szlaki wodne.
3. **Pokolenia 7–9:** kraje sąsiednie jako serwery/kraje startu:
   Czechy, Słowacja, Niemcy wschodnie, Ukraina zachodnia, Litwa.
4. **Pokolenia 10+:** cała Europa Meta Universum — mapa Europy
   zależnie od serwera i kraju startu gracza (pierwotny plan Marcusa).

Nowe regiony = nowe komórki siatki + definicje w
`UWorldMapSubsystem` + wpisy w rdzeniu NEON-a; świat rośnie bez
zmiany statystyk graczy.

## World Partition i Data Layers

- **Komórki World Partition: jedna komórka = jeden region**
  (150000 × 150000 cm), strumieniowane **per wyspa**: sąsiedztwa
  regionów ograniczają się do tej samej wyspy i regionów mostowych,
  więc morze nie ładuje lądu drugiej strony cieśniny. Streaming
  Source: gracz; zakres ładowania ~1 komórka — region gracza i sąsiedzi
  wyspy ładują się bez ekranów ładowania (`ActiveRegionRadius`).
- **Data Layers**: `Base` (teren wysp, morze, rzeki, drogi, światło —
  zawsze), `POI` (miasta, obozy, rynki, porty, tablice łowców,
  kryjówki gildii, latarnie, portale, mosty), `SeismicCracks`
  (tylko regiony sejsmiczne), `Creatures` (gniazda ręczne).
- Aktorzy proceduralni (`AProceduralWorldGenerator`) streamują się
  niezależnie per wyspa: region gracza + sąsiedzi wyspy, deterministyczny
  seed + pokolenie NEON-a, pamięć zniszczonych obiektów. Wybrzeża wysp
  generują plaże, klify, zatoki, wraki statków i rekwizyty portowe
  (`CoastalRock`, `BeachWreck`, `PortProp`).
- **HLOD** dla komórek (miasta i lasy z daleka), Nanite dla ruin,
  Lumen dla dnia/nocy wg prawdziwego zegara. Cel: 30 FPS na telefonach
  przy świecie 7,5 × 7,5 km.

## Kroki w edytorze

1. Poziom `L_Poland_MetaUniversum` jako Open World (World Partition),
   komórka 150000, siatka wyrównana do regionów (środki co 150000 cm,
   X od −375000 do 375000, Y od −375000 do 375000).
2. Landscape: archipelag 7,5 × 7,5 km — 7 wysp wynurzonych z morza
   (plugin Water: ocean archipelagu, rzeki Wisła/Odra/Warta, jeziora
   Mazur, wodospady Beskidów i Bieszczad); góry na Wyspie Południowej,
   niziny w centrum, wybrzeże Bałtyku na Wyspie Północnej, Puszcza
   Białowieska jako gęsty las. Brzegi wysp: plaże, klify, zatoki.
3. Drogi wysp: splajny/landscape roads wzdłuż `FWorldRoad::Waypoints`
   (tylko wewnątrz wysp), mosty w POI `RiverCrossing` i na cieśninach
   `FIslandBridge`; porty i trasy morskie z `FSeaPort`/`FSeaRoute`
   (nabrzeża, latarnie, statki jako aktorzy tras).
4. PlayerStart per region z tagiem nazwy regionu (`BielskoBiala`,
   `Krakow`, ..., `ZielonaGora`) przy obozach; pozycje:
   `GetSpawnPointForRegion`.
5. `AProceduralWorldGenerator` (0,0,0): seed, klasy Blueprint,
   gęstości; `APortalActor` w pozycjach POI portali (8 końców tras).
6. Lokacje kluczowe w pozycjach POI (warstwa `POI`): Dom NEON-a,
   miasta i miasteczka, kręgi runiczne (tag `RuneCircle`), szczyty,
   Puszcza Białowieska.
7. NavMeshBoundsVolume na cały teren; przebudowa nawigacji po ruinach.
8. Światło: DirectionalLight sterowany prawdziwym zegarem
   (`UNeonWorldSubsystem`), SkyAtmosphere, fog.
9. Serwer dedykowany: generator streamuje wokół lokalnego gracza —
   na serwerze `ActiveRegionRadius = 4` albo generacja ręczna regionów.

## Sejsmika od pierwszego dnia

Strefy sejsmiczne aktywne od startu (Kraków 5, Warszawa 7, Gdańsk 3,
Katowice 4, Rzeszów 2; Bielsko-Biała i Wrocław zawsze bezpieczne).
Ewolucja NEON-a przesuwa aktywność, zawsze tylko mniejszość regionów
jest sejsmiczna. Domy w regionach bezpiecznych są w pełni bezpieczne;
w sejsmicznych obrażenia stopniowe, naprawy i wzmocnienia
antysejsmiczne chronią dom gracza.

## Zasady budowy mapy

- Archipelag bez ekranów ładowania: World Partition per wyspa + HLOD + PCG.
- Natura dominuje: lasy, puszcza, rzeki, jeziora i morze; miasta jako
  wyspy cywilizacji w zieleni i wodzie; ruiny porośnięte roślinnością.
- Podróże: drogi wysp, statki z portów i mosty; portale NEON-a to rzadka magia.
- Deszcz dominuje: mokre powierzchnie (odbicia, kałuże), mgła nad wodą.
- Sejsmika tylko w strefach sejsmicznych; szczeliny runiczne nigdy
  w regionach o aktywności 0.
- Skala: obwód 30 km = 5 h pieszo przy 6 km/h — nie zmieniaj rozmiaru
  siatki bez przeliczenia skali (`GetEstimatedPerimeterWalkHours`).
