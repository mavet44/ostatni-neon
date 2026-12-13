# Last Neon — archipelag Meta Universum (mapa świata)

Świat 7,5×7,5 km przebudowany na **archipelag 7 wysp** rozdzielonych morzem. 19 regionów Polski żyje na wyspach; między wyspami pływa się łodzią (porty i trasy morskie), przechodzi mostami albo — rzadko — portalami NEON-a. Zwiedzenie całego archipelagu: **~5 h** (wybrzeża pieszo + rejsy; szacunek kodu `WorldMap.ApproxArchipelagoTourHours` ≈ 4,7 h samego ruchu).

## Wyspy i regiony

| Wyspa | Regiony | Charakter |
|---|---|---|
| **Wyspa Południowa** | Bielsko-Biała (bezpieczna), Katowice (sejsm. 4), Kraków (sejsm. 5), Rzeszów (sejsm. 2) | Góry (Beskidy/Tatry), klify, wodospady, neonowe ruiny |
| **Wyspa Centralna** | Łódź, Warszawa (sejsm. 7) | Serce archipelagu, Wisła |
| **Wyspa Zachodnia** | Opole, Wrocław (bezpieczna), Zielona Góra, Poznań, Gorzów | Długa wyspa Odry i Warty |
| **Wyspa Północna** | Szczecin, Bydgoszcz, Toruń, Gdańsk (sejsm. 3) | Wybrzeże Bałtyku, dolna Wisła |
| **Wyspa Jezior** | Olsztyn (Mazury) | Jeziora, runiczne świetliki |
| **Wyspa Puszczy** | Białystok | Puszcza Białowieska |
| **Wyspa Wschodnia** | Kielce, Lublin | Wyżyny wschodu |

Sejsmika jest **per region, nie per wyspa**: Bielsko-Biała i Wrocław są w pełni bezpieczne dla domów, nawet gdy inne regiony ich wysp drżą (Kraków/Katowice/Rzeszów na Południowej). Trzęsienia od startu gry; admin nie może złamać regionów bezpiecznych.

Morze między wyspami: cieśniny od ~150 m (mosty) do kilku km otwartego morza. Wybrzeża mają plaże (lądowanie łodzi), klify w górach, zatoki i półwyspy (kształt z szumu kątowego). Dno morza kryje skarby do nurkowania (kryształy neonu, złom).

## Porty (19 — po jednym na region)

Każdy region ma port/przystań na wybrzeżu najbliższym miastu, z pomostem, punktem spawnu łodzi i **tablicą ogłoszeń** (kontrakty łowców nagród). Porty morskie: Gdańsk, Szczecin. Rzeczne: Warszawa, Kraków, Toruń, Bydgoszcz, Wrocław, Poznań, Gorzów, Zielona Góra, Opole, Rzeszów, Lublin, Białystok, Bielsko-Biała. Jeziorny: Olsztyn. Kanałowe: Łódź, Katowice, Kielce.

W porcie: budowa łodzi (tratwa / żaglowa / neonowa), kupno za złom, naprawa, przyjęcie kontraktów z tablicy.

## Trasy morskie (22) i czasy podróży

Czas = odległość / prędkość łodzi × mnożnik pogody (mżawka ×1,10, deszcz ×1,25, śnieg ×1,40, burza neonowa ×1,80). Łodzie: tratwa 3,5 m/s, żaglowa 6 m/s, neonowa 9,5 m/s. Tabela dla łodzi żaglowej (bezchmurnie / deszcz / burza), odległości zweryfikowane geometrycznie:

| Trasa | Odległość | Bezchmurnie | Deszcz | Burza |
|---|---|---|---|---|
| Katowice → Łódź (Cieśnina Śląska) | 1177 m | 3,3 min | 4,1 | 5,9 |
| Poznań → Łódź | 1820 m | 5,1 | 6,3 | 9,1 |
| Gorzów → Szczecin | 1154 m | 3,2 | 4,0 | 5,8 |
| Poznań → Bydgoszcz | 1191 m | 3,3 | 4,1 | 6,0 |
| Toruń → Warszawa | 2128 m | 5,9 | 7,4 | 10,6 |
| Warszawa → Gdańsk (ekspres Wisły) | 2740 m | 7,6 | 9,5 | 13,7 |
| Gdańsk → Olsztyn | 1526 m | 4,2 | 5,3 | 7,6 |
| Olsztyn → Białystok | 2159 m | 6,0 | 7,5 | 10,8 |
| Olsztyn → Warszawa | 2751 m | 7,6 | 9,6 | 13,8 |
| Warszawa → Białystok | 1092 m | 3,0 | 3,8 | 5,5 |
| Warszawa → Lublin | 1853 m | 5,1 | 6,4 | 9,3 |
| Białystok → Lublin | 1398 m | 3,9 | 4,9 | 7,0 |
| Kielce → Kraków | 987 m | 2,7 | 3,4 | 4,9 |
| Lublin → Rzeszów | 2794 m | 7,8 | 9,7 | 14,0 |
| Kraków → Warszawa | 2297 m | 6,4 | 8,0 | 11,5 |
| Bielsko-Biała → Katowice (kanał) | 1523 m | 4,2 | 5,3 | 7,6 |
| Kraków → Rzeszów | 1578 m | 4,4 | 5,5 | 7,9 |
| Wrocław → Poznań | 2456 m | 6,8 | 8,5 | 12,3 |
| Poznań → Gorzów | 905 m | 2,5 | 3,1 | 4,5 |
| Szczecin → Gdańsk (Szlak Bałtycki) | 3071 m | 8,5 | 10,7 | 15,4 |
| Gdańsk → Toruń | 1545 m | 4,3 | 5,4 | 7,7 |
| Bydgoszcz → Toruń | 822 m | 2,3 | 2,9 | 4,1 |

Rejsy wieloodcinkowe: `WorldMap.FindSeaPath` (BFS po grafie portów). Pogoda morska: fale wg pogody i karmy NEON-a; burze neonowe uszkadzają łódź i gracza (tratwa najwrażliwsza, łódź neonowa odporna), dobra karma uspokaja morze. Rozbicie łodzi = wyrzucenie na najbliższą plażę. Swobodna żegluga kończy się lądowaniem na plaży. Bez łodzi można pływać i nurkować (tlen, zimno po wyjściu z wody).

## Mosty (3)

- **Most A4** Opole ↔ Katowice (536 m) — Zachodnia ↔ Południowa.
- **Most Wisły Południowej** Warszawa ↔ Kielce (248 m) — Centralna ↔ Wschodnia.
- **Most Mazurski** Gdańsk ↔ Olsztyn (234 m) — Północna ↔ Jezior.

Drogi lądowe istnieją tylko wewnątrz wysp (15 dróg). Portale NEON-a (5) zostają rzadką alternatywą — zła karma je zamyka.

## Implementacja

- `WorldMap.cs` — `ArchipelagoData` (wyspy, maska lądu z zatokami), wyspy/porty/trasy/mosty/drogi/portale, `GetLandRegionAtPosition` (null na morzu), śledzenie wyspy i wejścia na morze.
- `TerrainBiomes.cs` — `SampleHeight` z maską wysp (plaże, klify, dno morza), rzeki wyspowe, generator: wyspy, porty z tablicami, mosty, morze, skarby dna, wodospady.
- `BoatTravel.cs` — łodzie, rejsy, ryzyko burz, plaże, wrak.
- `WaterSystem.cs` — morze archipelagu, fale wg pogody/karmy, jeziora, wodospady, kałuże.
- Minimapa (HUD): lokalna z wybrzeżami/portami/trasą rejsu + przegląd archipelagu (M).
