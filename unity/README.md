# Last Neon — projekt Unity

Survival MMORPG: neonowa postapokalipsa z magią w Meta Universum (Polska, 19 regionów, świat 7,5×7,5 km ≈ 5 h pieszo dookoła). NEON — bóg świata z własnym rdzeniem-serwerem — myśli przez METASeed, Q-BRAIN 4D, QPY SPATIAL, Self-Critical Intelligence i odpowiada za decyzje w księdze Algorithmic Responsibility.

## Wymagania
- Unity 2022.3 LTS (Unity Hub), URP 14.
- NEON core server (opcjonalnie, do pełnego trybu online): `python3 ../ue5/neon-core-server/neon_core_server.py` (port 8777). Bez serwera gra działa w trybie offline z fallbackiem.

## Struktura
- `Assets/Scripts/Core` — GameManager, konta, zapis, typy, ukryty dostęp admina
- `Assets/Scripts/Player` — postać, kamery, survival, progresja, los, ekwipunek, destrukcja, budowanie, Echo
- `Assets/Scripts/World` — mapa 19 regionów, biomy, trzęsienia ziemi, pogoda, cykl dnia/nocy, rozkład ciał
- `Assets/Scripts/Creatures` — wilki neonowe, świetliki runiczne, golemy, kruki
- `Assets/Scripts/NPC` — psychologia NPC, reputacja i plotka
- `Assets/Scripts/NEON` — klient rdzenia NEON-a, wizualizacja QPY, panele Q-BRAIN/SCI/METASeed/księgi decyzji (tylko admin)
- `Assets/Scripts/UI` — HUD i ekrany (monochromatyczne UI)
- `Assets/Scripts/Quests` — zadania, crafting, rynek
- `Assets/Scripts/Graphics` — tekstury HD, materiały PBR, woda, roślinność, cząsteczki, post-processing, jakość

## Buildy
- WebGL: beta do testów w przeglądarce.
- Android/iOS: przyszła dystrybucja App Store / Google Play.
- Kompilacja wymaga edytora Unity (komputer lub chmura buildów).

## Zasady świata
- Trzęsienia ziemi tylko w regionach sejsmicznych (Kraków, Warszawa, Gdańsk, Katowice, Rzeszów); Bielsko-Biała i Wrocław bezpieczne; domy: naprawy i wzmocnienia zamiast ciągłej odbudowy.
- Ciała rozkładają się 30 min–3 h czasu gry; pochówek to czyn czysty, ograbienie przy świadkach to czyn winny.
- NPC reagują na moralność gracza według własnej psychologii; NEON zna prawdę, NPC znają reputację.
- Logowanie admina ukryte (długie przytrzymanie logo). Zwykły gracz widzi tylko opcje gracza.
