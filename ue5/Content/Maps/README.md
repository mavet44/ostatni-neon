# Mapy Last Neon — Meta Universum

## Mapa startowa: `L_Poland_MetaUniversum`

Pierwszy świat Meta Universum to Polska po upadku cywilizacji: neonowa
postapokalipsa z magią. Mapa budowana jest w systemie **World Partition**
(strumieniowanie komórek świata) z podziałem na 5 regionów startowych.

### Układ regionów

Każdy region zajmuje kwadrat **80000 × 80000 cm (800 m)** w jednostkach UE.
Osie: `+X` = północ, `+Y` = wschód, `+Z` = góra. Środki regionów:

```
                        +X (północ)
                             ^
              [ Gdańsk ]     |        ( 80000,     0)
                             |
   [ Wrocław ]               |   [ Warszawa ]
   (     0, -80000)          |   (     0,  80000)
                             |
              [ Bielsko-Biała ] [ Kraków ]
              (-80000,     0)   (-80000,  80000)
                             |
                        +Y (wschód) -->
```

Komórki siatki bez regionu (środek mapy i narożniki) to **dzicz buforowa**
między regionami — `UWorldMapSubsystem::GetRegionAtLocation` przypisuje je
do najbliższego regionu, więc gracz nigdy nie jest „poza światem".
Definicje regionów (granice, biomy, POI, spawny, sąsiedztwa) są w kodzie:
`Source/LastNeon/World/WorldMapSubsystem.cpp` (`BuildRegionDefinitions`).
Teren (Landscape) buduje się w edytorze pod ten układ — kod nie tworzy terenu.

### Regiony, biomy i sejsmika

**Trzęsienia ziemi występują tylko w regionach sejsmicznych**
(`SeismicActivity > 0` w stanie NEON-a — decyzja admina Marcusa).
Startowo sejsmiczne są **Kraków (5), Warszawa (7) i Gdańsk (3)**;
**Bielsko-Biała i Wrocław mają 0 i są bezpieczne**. NEON przesuwa aktywność
sejsmiczną między regionami w cyklach ewolucji (zawsze 1–3 regiony
sejsmiczne z 5), więc tabela pokazuje stan startowy, a żywy stan zawsze
pochodzi z `UNeonWorldSubsystem` (`IsLocationInSeismicZone` w mapie świata
pyta NEON-a). Szczeliny runiczne i POI z flagą `bSeismicZoneOnly` istnieją
tylko w aktywnych strefach sejsmicznych.

| Region | Biom | Neon / Magia / Zagrożenie / Roślinność (start) | Sejsmika (start) | Charakter |
|---|---|---|---|---|
| Bielsko-Biała | Góry | 2 / 2 / 1 / 3 | **0 — bezpieczny** | Region startowy Marcusa, Dom NEON-a, Beskidy |
| Kraków | Ruiny miasta | 3 / 2 / 3 / 1 | **5 — strefa sejsmiczna** | Ruiny starego miasta, krąg runiczny Wawelu |
| Wrocław | Dolina rzeki | 2 / 1 / 2 / 0 | **0 — bezpieczny** | Dolina Odry, migracje stworzeń |
| Warszawa | Neonowe pustkowie | 4 / 3 / 4 / 1 | **7 — strefa sejsmiczna** | Neonowe centrum, najlepsze łupy, portal |
| Gdańsk | Wybrzeże | 3 / 4 / 3 / 1 | **3 — strefa sejsmiczna** | Wybrzeże Bałtyku, kruki runiczne, burze neonowe |

### Punkty zainteresowania (POI)

POI definiuje `UWorldMapSubsystem` (nazwy techniczne do zadań i UI):

| Region | POI |
|---|---|
| Bielsko-Biała | **Dom NEON-a** (`NeonHouse_Bielsko`), Obóz Ocalałych, Rynek Bielski, Portal Beskidzki, Ruiny Szyndzielni, punkt startowy |
| Kraków | Obóz nad Wisłą, Targ na Rynku Głównym, **Krąg Runiczny Wawelu**, Ruiny Starego Miasta, Strefa Anomalii — Kazimierz, Szczelina Runiczna — Podgórze *(tylko strefa sejsmiczna)*, punkt startowy |
| Wrocław | Obóz na Odrze, Targ Wrocławski, Ruiny Dzielnic Wrocławia, Anomalia Neonowa — Nadodrze, punkt startowy |
| Warszawa | Obóz Powiśle, Bazar Neonowy, **Portal Warszawski**, Ruiny Śródmieścia, Strefa Anomalii — Centrum, Szczelina Runiczna — Praga *(tylko strefa sejsmiczna)*, punkt startowy |
| Gdańsk | Obóz Portowy, Targ Rybny, **Krąg Runiczny Wybrzeża**, Ruiny Stoczni, Szczelina Runiczna — Żuraw *(tylko strefa sejsmiczna)*, punkt startowy |

Każdy region ma obóz ocalałych z rynkiem i punkt startowy przy obozie
(`GetSpawnPointForRegion`). Obiekty proceduralne (drzewa, skały, ruiny,
wraki, kamienie runiczne, szczeliny) stawia `AProceduralWorldGenerator`
z zachowaniem min. 1500 cm od POI i spawnów; ręczne lokacje kluczowe
(Dom NEON-a, obozy, portale) buduje się w edytorze w pozycjach POI.

## World Partition i Data Layers

- **Komórki World Partition: jedna komórka = jeden region** (80000 × 80000 cm).
  Ustaw rozmiar komórki na 80000 i wyrównaj siatkę do środków regionów,
  żeby granice komórek pokrywały się z granicami regionów z kodu.
  Streaming Source: gracz; zakres ładowania ~1 komórka (region gracza
  + sąsiedzi, jak w generatorze proceduralnym).
- **Data Layers** (warstwy danych dla aktorów ręcznych na mapie):
  - `Base` — teren, woda, drogi, oświetlenie (zawsze aktywna),
  - `POI` — budynki lokacji kluczowych: Dom NEON-a, obozy, rynki, portale,
  - `SeismicCracks` — ręczne szczeliny/efekty sejsmiczne; aktywna tylko
    dla regionów sejsmicznych (runtime przełącza system sejsmiczny),
  - `Creatures` — ręczne gniazda/patrole stworzeń poza generatorem.
- Aktorzy proceduralni z `AProceduralWorldGenerator` nie są zapisywani
  w komórkach — generator sam streamuje regiony (region gracza + sąsiedzi
  do `ActiveRegionRadius`), niezależnie od World Partition.
- **HLOD**: włącz HLOD dla komórek regionów (ruiny i lasy z daleka),
  Nanite dla meshy ruin i skał, Lumen dla światła dnia/nocy zgodnego
  z prawdziwym zegarem. Cel: stabilne 30 FPS na telefonach.

## Kroki w edytorze (zbudowanie mapy)

1. Utwórz poziom `L_Poland_MetaUniversum` jako **Open World** (World Partition).
2. Landscape: jeden teren obejmujący siatkę regionów (X od −120000 do 120000,
   Y od −120000 do 120000) — wysokość terenu dowolna, generator dopasowuje
   obiekty trace'em w dół (fallback: `Center.Z` regionu = 0).
3. World Partition: rozmiar komórki 80000, siatka wyrównana do regionów;
   utwórz Data Layers `Base`, `POI`, `SeismicCracks`, `Creatures`
   i przypisz ręcznych aktorów do warstw.
4. **PlayerStart per region**: po jednym (lub kilku) PlayerStart przy obozie
   każdego regionu, z **tagiem równym nazwie regionu**:
   `BielskoBiala`, `Krakow`, `Wroclaw`, `Warszawa`, `Gdansk`.
   Pozycje startowe z kodu: `UWorldMapSubsystem::GetSpawnPointForRegion`.
   `ALastNeonGameMode::ChoosePlayerStart_Implementation` wybiera start
   regionu startowego konta; bez tagu wraca do zachowania bazowego.
5. Postaw **AProceduralWorldGenerator** (dowolna pozycja, np. 0,0,0):
   ustaw `WorldSeed`, klasy Blueprint obiektów (drzewo/skała/ruina/wrak/
   kamień runiczny) i stworzeń oraz gęstości. Domyślne klasy C++ działają
   bez assetów (mesh przypisuje się w Blueprint).
6. Lokacje kluczowe w pozycjach POI (warstwa `POI`): Dom NEON-a koło
   Bielska-Białej, obozy z rynkami, portale, kręgi runiczne (aktorzy
   z tagiem `RuneCircle` przyciągają świetliki).
7. **NavMesh**: NavMeshBoundsVolume na cały teren regionów; przebuduj
   nawigację po postawieniu ruin (wilki/golemy używają AI + NavMesh).
8. Światło: DirectionalLight (słońce/księżyc steruje `UNeonWorldSubsystem`
   prawdziwym zegarem), SkyAtmosphere, fog; opcjonalnie plugin Water
   dla Odry, Wisły i wybrzeża Gdańska.
9. Serwer dedykowany: generator streamuje wokół lokalnego gracza, więc na
   serwerze ustaw `ActiveRegionRadius = 4` (wszystkie regiony) albo
   generuj regiony ręcznie — patrz ograniczenia w raporcie mapy świata.

## Sejsmika od pierwszego dnia

Strefy sejsmiczne są aktywne od startu świata (Kraków 5, Warszawa 7,
Gdańsk 3; Bielsko-Biała i Wrocław bezpieczne) — system trzęsień działa
od pierwszego dnia gry, bez odblokowywania. Ewolucja NEON-a może z czasem
przesuwać aktywność między regionami (zawsze tylko część regionów jest
sejsmiczna). Domy w regionach bezpiecznych są w pełni bezpieczne;
w sejsmicznych obrażenia są stopniowe, a gracz dokupuje naprawy
i wzmocnienia antysejsmiczne.

## Zasady budowy mapy

- World Partition + HLOD dla wydajności na telefonach (30 FPS).
- PCG (Procedural Content Generation) docelowo do roślinności i ruin;
  parametry gęstości generatora są UPROPERTY — te same wartości zasilą
  graf PCG. Ręczne lokacje kluczowe zawsze w edytorze.
- Sejsmika tylko w strefach sejsmicznych: szczeliny runiczne i warstwa
  `SeismicCracks` nigdy w regionach o aktywności 0.
- W przyszłości: mapa Europy i kolejne światy Meta Universum jako osobne
  poziomy/serwery (nowe regiony = nowe komórki siatki + definicje w kodzie).
