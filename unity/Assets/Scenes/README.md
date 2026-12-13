# Sceny Last Neon (Unity)

## Boot
Ekran startowy: tylko logo Amazing Legacy (oryginalny futurystyczno-brutalistyczny monolit z neonową szczeliną N) + napis BETA. Żadnego tekstu o twórcach. Komponent: `SplashScreen`.

## MainMenu
Tytuł LAST NEON (weryfikacja plików %), logowanie gracza (`LoginScreen` — tylko opcje gracza), ustawienia (`SettingsScreen`), ładowanie (`LoadingScreen`). Ukryte logowanie admina: długie przytrzymanie logo (2 s) otwiera ukryte pole kodu admina — zwykły gracz nigdy go nie widzi.

## Poland_MetaUniversum
Świat gry: **archipelag 7 wysp** na terenie 7,5×7,5 km (19 regionów Polski na wyspach, morze między nimi), porty z tablicami ogłoszeń, trasy morskie, mosty, drogi wewnątrz wysp i portale NEON-a, NavMesh per wyspa, oświetlenie URP (profil DarkBrutalist), pogoda deszczowa i mgła nad wodą, trzęsienia ziemi w regionach sejsmicznych, NPC (pełna wolność zabijania i konsekwencje śmierci), stworzenia, ciała i rozkład (CorpseSystem), karma NEON-a, kontrakty łowców/zabójców, panele NEON-a tylko dla admina.

## Kroki w edytorze
1. Utwórz sceny o powyższych nazwach i dodaj je do Build Settings (już wpisane w EditorBuildSettings).
2. Boot: Canvas + SplashScreen, obraz logo, tekst BETA.
3. MainMenu: Canvas z TitleScreen, LoginScreen, SettingsScreen, LoadingScreen; logo z komponentem HiddenAdminLogin (długie przytrzymanie).
4. Poland_MetaUniversum: Terrain 7500×7500 m (wysokości z TerrainBiomes.SampleHeight — maska wysp daje plaże, klify i dno morza), WorldMap, ProceduralWorldGenerator (wyspy/porty/mosty/morze), WaterSystem (morze archipelagu), NavMeshSurface per wyspa, DirectionalLight + DayNightCycle, Volume z PostProcessingSetup, PlayerStart w Bielsko-Białej (Wyspa Południowa). Systemy KarmaSystem/ContractSystem/NpcDeathConsequences GameManager tworzy automatycznie; prefaby Player dostają WeaponSystem/PoisonSystem/BoatTravel automatycznie.
