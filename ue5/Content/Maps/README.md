# Mapy Last Neon — Meta Universum

## Mapa: `L_Poland_MetaUniversum` — ciągły otwarty świat (etap 4)

Etap 4 (decyzja NEON-a z pokolenia 4, razem z adminem Marcusem):
**jeden duży, ciągły otwarty świat w stylu GTA 6** — cała Polska
wojewódzka bez ekranów ładowania między regionami. Miasta są gęstymi
centrami, między nimi miasteczka powiatowe, wioski, lasy, rzeki,
ruiny i dzicz. World Partition strumieniuje komórki świata wokół
gracza, więc podróż drogą przez cały kraj odbywa się bez przerw.

### Skala świata: 5 godzin dookoła

- Świat: **7,5 × 7,5 km** (siatka 5 × 5 komórek po 1,5 km),
  obwód ok. **30 km**.
- Prędkość chodzenia postaci: ok. **6 km/h** (167 cm/s,
  `ALastNeonCharacter::WalkSpeed`) → obejście świata dookoła pieszo
  zajmuje **ok. 5 godzin**. Sprint ok. 15 km/h (420 cm/s) skraca to
  do ok. 2 godzin.
- Kod: `UWorldMapSubsystem::GetWorldPerimeterMeters()` i
  `GetEstimatedPerimeterWalkHours()` liczą obwód i czas z granic świata.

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

Komórki bez regionu (południowe pasmo górskie, Podlasie) to dzicz
buforowa — `GetRegionAtLocation` przypisuje je do najbliższego
regionu, więc gracz nigdy nie jest poza światem. Definicje regionów
(granice, biomy, POI, spawny, sąsiedztwa, drogi, portale) są w kodzie:
`Source/LastNeon/World/WorldMapSubsystem.cpp`.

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

### Drogi i portale

- **Drogi** (`FWorldRoad`, 32 trasy): autostrady (A1, A2, A4, S3),
  drogi regionalne i szlaki górskie łączą miasta przez dzicz.
  Podróż pieszo/pojazdem drogą to główny sposób przemieszczania się;
  `FindRoadRoute` (BFS) wyznacza trasę między regionami. Obiekty
  proceduralne nie spawnują się na drogach; przy drogach leżą wraki.
- **Portale NEON-a** (`APortalActor`, 4 trasy): Bielsko-Biała ↔
  Warszawa, Gdańsk ↔ Kraków, Poznań ↔ Lublin, Szczecin ↔ Olsztyn.
  Rzadka, magiczna alternatywa: koszt 30 energii + 20 many, cooldown
  120 s, wymaga odkrycia obu końców trasy. NEON zamyka portale przy
  trzęsieniu lub burzy neonowej w regionie trasy (`UNeonWorldSubsystem::
  IsPortalOpen`, rdzeń serwera zwraca `portals` w `/world-state`).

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
  (150000 × 150000 cm). Streaming Source: gracz; zakres ładowania
  ~1 komórka — region gracza i sąsiedzi ładują się bez ekranów
  ładowania, jak w generatorze proceduralnym (`ActiveRegionRadius`).
- **Data Layers**: `Base` (teren, woda, drogi, światło — zawsze),
  `POI` (miasta, obozy, rynki, portale, mosty), `SeismicCracks`
  (tylko regiony sejsmiczne), `Creatures` (gniazda ręczne).
- Aktorzy proceduralni (`AProceduralWorldGenerator`) streamują się
  niezależnie: region gracza + sąsiedzi (siatka + drogi), deterministyczny
  seed + pokolenie NEON-a, pamięć zniszczonych obiektów.
- **HLOD** dla komórek (miasta i lasy z daleka), Nanite dla ruin,
  Lumen dla dnia/nocy wg prawdziwego zegara. Cel: 30 FPS na telefonach
  przy świecie 7,5 × 7,5 km.

## Kroki w edytorze

1. Poziom `L_Poland_MetaUniversum` jako Open World (World Partition),
   komórka 150000, siatka wyrównana do regionów (środki co 150000 cm,
   X od −375000 do 375000, Y od −375000 do 375000).
2. Landscape: jeden ciągły teren 7,5 × 7,5 km — góry na południu
   (Beskidy/Tatry/Bieszczady), niziny w centrum, pojezierze mazurskie,
   wybrzeże Bałtyku na północy; rzeki Wisła/Odra/Warta (plugin Water),
   jeziora Mazur i Puszcza Białowieska jako gęsty las.
3. Drogi: splajny/landscape roads wzdłuż `FWorldRoad::Waypoints`
   (32 trasy z kodu), mosty w POI `RiverCrossing`.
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

- Ciągły świat bez ekranów ładowania: World Partition + HLOD + PCG.
- Drogi są główną podróżą; portale NEON-a to rzadka magia.
- Sejsmika tylko w strefach sejsmicznych; szczeliny runiczne nigdy
  w regionach o aktywności 0.
- Skala: obwód 30 km = 5 h pieszo przy 6 km/h — nie zmieniaj rozmiaru
  siatki bez przeliczenia skali (`GetEstimatedPerimeterWalkHours`).
