# Sceny Last Neon (Unity)

## Boot
Ekran startowy: tylko logo Amazing Legacy (oryginalny futurystyczno-brutalistyczny monolit z neonową szczeliną N) + napis BETA. Żadnego tekstu o twórcach. Komponent: `SplashScreen`.

## MainMenu
Tytuł LAST NEON (weryfikacja plików %), logowanie gracza (`LoginScreen` — tylko opcje gracza), ustawienia (`SettingsScreen`), ładowanie (`LoadingScreen`). Ukryte logowanie admina: długie przytrzymanie logo (2 s) otwiera ukryte pole kodu admina — zwykły gracz nigdy go nie widzi.

## Poland_MetaUniversum
Świat gry: ciągły teren 7,5×7,5 km, 19 regionów Polski, drogi i portale, NavMesh, oświetlenie URP (profil DarkBrutalist), pogoda, trzęsienia ziemi w regionach sejsmicznych, NPC, stworzenia, ciała i rozkład (CorpseSystem), panele NEON-a tylko dla admina.

## Kroki w edytorze
1. Utwórz sceny o powyższych nazwach i dodaj je do Build Settings (już wpisane w EditorBuildSettings).
2. Boot: Canvas + SplashScreen, obraz logo, tekst BETA.
3. MainMenu: Canvas z TitleScreen, LoginScreen, SettingsScreen, LoadingScreen; logo z komponentem HiddenAdminLogin (długie przytrzymanie).
4. Poland_MetaUniversum: Terrain 7500×7500 m, WorldMap, ProceduralWorldGenerator, NavMeshSurface, DirectionalLight + DayNightCycle, Volume z PostProcessingSetup, PlayerStart w Bielsko-Białej.
