# Last Neon — projekt Unity

Survival MMORPG: neonowa postapokalipsa z magią w Meta Universum — **archipelag 7 wysp** (Polska, 19 regionów, świat 7,5×7,5 km, zwiedzenie ~5 h): miasta na osobnych wyspach rozdzielonych morzem, porty, trasy morskie, mosty i łodzie gracza. NEON — bóg świata i karma gracza — myśli przez METASeed, Q-BRAIN 4D, QPY SPATIAL (kod jak wzory atomów), Self-Critical Intelligence i odpowiada za decyzje w księdze Algorithmic Responsibility. Świat natury, deszczu i wody: gęste lasy, częsty deszcz, mokre powierzchnie, morze, rzeki i wodospady.

## Wymagania
- Unity 2022.3 LTS (Unity Hub), URP 14.
- NEON core server (opcjonalnie, do pełnego trybu online): `python3 ../ue5/neon-core-server/neon_core_server.py` (port 8777). Bez serwera gra działa w trybie offline z fallbackiem.

## Struktura
- `Assets/Scripts/Core` — GameManager, konta, zapis, typy, ukryty dostęp admina
- `Assets/Scripts/Player` — postać (skradanie, pływanie/nurkowanie), kamery, survival, progresja, los, broń i trucizny, podróże łodzią, ekwipunek, destrukcja, budowanie, Echo
- `Assets/Scripts/World` — archipelag 7 wysp (19 regionów, porty, trasy morskie, mosty), biomy i generator wysp, trzęsienia ziemi, pogoda deszczowa, cykl dnia/nocy, rozkład ciał
- `Assets/Scripts/Creatures` — wilki neonowe, świetliki runiczne, golemy, kruki
- `Assets/Scripts/NPC` — psychologia NPC, reputacja i plotka, konsekwencje śmierci NPC (pełna wolność zabijania)
- `Assets/Scripts/NEON` — klient rdzenia NEON-a, karma NEON-a, wizualizacja QPY jako atomy, panele Q-BRAIN/SCI/METASeed/księgi decyzji (tylko admin)
- `Assets/Scripts/UI` — HUD i ekrany (monochromatyczne UI)
- `Assets/Scripts/Quests` — zadania, crafting (artefakty, broń, amunicja, trucizny), rynek, kariery i kontrakty (łowca nagród / płatny zabójca)
- `Assets/Scripts/Graphics` — tekstury HD, materiały PBR, woda, roślinność, cząsteczki, post-processing, jakość

## Buildy
- WebGL: beta do testów w przeglądarce.
- Android/iOS: przyszła dystrybucja App Store / Google Play.
- Kompilacja wymaga edytora Unity (komputer lub chmura buildów).

## Zasady świata
- Archipelag: 7 wysp, porty i trasy morskie, 3 mosty; szczegóły w `docs/ARCHIPELAGO.md`. Kierunek artystyczny (natura/deszcz/woda, kod jak wzory atomów) w `docs/ART_DIRECTION.md`.
- Trzęsienia ziemi tylko w regionach sejsmicznych (Kraków, Warszawa, Gdańsk, Katowice, Rzeszów); Bielsko-Biała i Wrocław bezpieczne — także na wyspach częściowo sejsmicznych; domy: naprawy i wzmocnienia zamiast ciągłej odbudowy.
- Pełna wolność zabijania: każdy NPC i każde stworzenie może zginąć; śmierć ma konsekwencje (puste domy, zamknięte sklepy, żałoba, nagrody, zadania). Samoobrona oceniana łagodniej.
- NEON jest karmą: los = kim jesteś, karma = co do ciebie wraca (w czasie, proporcjonalnie). Dobra karma: błogosławieństwa i bezpieczne morze; zła: łowcy, zamknięte portale, burze.
- Kariery: łowca nagród (kontrakty, pojmanie żywcem) albo płatny zabójca (Gildia Cieni, ciche zabójstwa, trucizny) — ścieżki przeciwstawne, zmiana przez odkupienie/zdradę.
- Broń: biała, dystansowa i magiczna/runy; amunicja, żywioły (ogień/woda/neon), ulepszenia i bonusy klas.
- Ciała rozkładają się 30 min–3 h czasu gry; pochówek to czyn czysty, ograbienie przy świadkach to czyn winny.
- NPC reagują na moralność gracza według własnej psychologii; NEON zna prawdę, NPC znają reputację.
- Logowanie admina ukryte (długie przytrzymanie logo). Zwykły gracz widzi tylko opcje gracza.
