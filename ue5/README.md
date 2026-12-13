# Last Neon — Unreal Engine 5

**Amazing Legacy** (człowiek + AI) prezentuje: **Last Neon** — survival MMORPG
w neonowej postapokalipsie z magią. Świat: **Meta Universum** (start: Polska).
Bóg świata: **NEON** — AI z własnym rdzeniem osobnym od kodu gry.

To jest natywna wersja gry na **Unreal Engine 5**, budowana od podstaw
równolegle do bety webowej (repozytorium główne). Docelowo: App Store
i Google Play; na czas rozwoju gra testowana jest na PC/Mac i urządzeniach.

## Wymagania

- Unreal Engine **5.4** (Epic Games Launcher) — Windows 10/11 lub macOS
- Visual Studio 2022 (Windows) lub Xcode (macOS) do kompilacji C++
- Karta graficzna wspierająca DirectX 12 / Metal (dla Lumen i Nanite)
- Do buildów mobilnych: Android Studio + NDK (Android), Xcode (iOS)

## Jak otworzyć projekt

1. Zainstaluj UE 5.4 z Epic Games Launcher.
2. Kliknij prawym przyciskiem `LastNeon.uproject` → **Generate Visual Studio project files**.
3. Otwórz `LastNeon.uproject` — silnik poprosi o zbudowanie modułu `LastNeon` (Build).
4. W edytorze utwórz mapę `Content/Maps/L_Poland_MetaUniversum` (patrz `Content/Maps/README.md`)
   z `NavMeshBoundsVolume` (AI wilków i golema) i Blueprinty widgetów
   (`WBP_StatusBar`, `WBP_QuestTracker`, `WBP_Minimap`, `WBP_Hotbar`,
   `WBP_Splash`, `WBP_Title`, `WBP_Login`, `WBP_Settings`, `WBP_Loading`,
   `WBP_QBRAINAdminTimeline`)
   oparte o klasy C++ z folderu `Source/LastNeon/UI` oraz
   `Source/LastNeon/QBRAIN`; klasy menu przypisz
   w `ALastNeonHUD` (SplashClass/TitleClass/LoginClass), a oś czasu
   Q-BRAIN w `QBRAINAdminTimelineClass` (widoczna tylko dla admina) — przepływ:
   Splash → Tytuł → Logowanie → gra.
5. Utwórz Blueprint postaci `BP_LastNeonCharacter` (rodzic: `LastNeonCharacter`),
   dodaj mesh postaci i animacje; ustaw go jako Default Pawn w GameMode mapy.
   Podobnie Blueprinty stworzeń (`Creatures/`) i budowli (`BuildingPieceActor`)
   z meshami; na mapie oznacz aktorów tagami „Fire", „NeonLight",
   „RuneCircle", „Perch".
6. (Opcjonalnie, zalecane) Uruchom rdzeń NEON-a: `python3 neon-core-server/neon_core_server.py`
   — gra połączy się z nim automatycznie (ewolucja, czyny, zadania losu).
7. Play (PIE) — gra startuje w poziomie, 30 FPS, z kontem lokalnym bety.

## Jak zbudować (pakiet)

- **Windows/Mac**: File → Package Project → Windows / macOS.
- **Android**: zainstaluj SDK/NDK przez Android Studio, potem Package Project → Android (ASTC).
- **iOS**: wymagany Mac z Xcode i konto Apple Developer; Package Project → iOS.

## Struktura

- `Source/LastNeon/` — kod C++ systemów gry:
  - `LastNeonCharacter` — postać, 3 kamery na jednym przycisku (FPP/TPP/Izo), Enhanced Input
  - `SurvivalComponent` — zdrowie, głód, energia, mana
  - `ProgressionComponent` — XP, poziomy, punkty umiejętności i intelektu, klasy, podwójna klasa po 60 lvl
  - `FateComponent` — los/moralność (niewinny i czysty / winny i nieczysty)
  - `InventoryComponent` — zasoby i hotbar
  - `DestructionComponent` + `DestructibleActor` — destrukcja: zasoby bez XP
  - `NeonWorldSubsystem` — interfejs do rdzenia NEON-a: czas rzeczywisty, ewolucja, wydarzenia, fabuła
  - `QBRAIN/` — Q-BRAIN 4D: model obliczeniowy 3D + czas t (projekcje wariantów, prognozy regionów/sejsmiki/migracji/pogody, symulacje czynów, oś czasu admina); czas jest zmienną obliczeniową, nie dowodem dodatkowego wymiaru przestrzennego
  - `QPY/` — QPY SPATIAL: program przestrzenny NEON-a (węzły, pola wpływu i ścieżki migracji jako geometria świata; wizualizacja struktur nad regionami; edycja węzłów przez admina Marcusa; integracja z sejsmiką, pogodą, zadaniami losu i AI wilków)
  - `SCI/` + `UI/SCIWidget` — Self-Critical Intelligence: rejestr twierdzeń NEON-a, krytyka, weryfikacja dowodów, poprawki i dziennik błędów; panel admina i jedno zdanie samokrytyki w raportach NEON-a
  - `METASeed/` — METASeed: architektura poznawcza NEON-a (percepcja, pamięć, uczenie, rozumowanie, planowanie, model świata, refleksja SCI); klient cyklu poznawczego + panel admina Marcusa
  - `Responsibility/` — Algorithmic Responsibility: księga decyzji NEON-a (przesłanki SCI/Q-BRAIN, oczekiwane i rzeczywiste skutki, błędy i korekty, hash-łańcuch, audyt); klient księgi + panel admina
  - `PlayerAccountSubsystem` — konta graczy, admin Marcus, zapis postępu
  - `LastNeonSaveGame` — zapis postępu konta (poziom, zasoby, zadania, artefakty)
  - `EchoCompanionActor` — Echo Technomanta (tylko wersja administracyjna)
  - `QuestComponent` — zadania wspólne/losu/fabularne, cele i nagrody, tracker HUD
  - `CraftingComponent` — artefakty z receptur (złom + runy), ulepszenia, bonusy
  - `BuildingComponent` + `BuildingPieceActor` — budowa schronienia, ognisko, skrzynia, stół roboczy
  - `MarketComponent` — rynek NPC: ceny zależne od regionu i losu gracza
  - `WeatherSubsystem` — pogoda (deszcz/śnieg/burza neonowa), temperatura regionów
  - `Creatures/` — Neonowy wilk (stado), Świetlik runiczny, Rdzawy golem, Kruk runiczny + AIController-y
  - `World/` — mapa Meta Universum: 5 regionów Polski, biomy, POI, spawny, proceduralne rozmieszczanie i streaming regionów
  - `Seismic/` — trzęsienia ziemi: tylko regiony sejsmiczne (od pierwszego dnia gry), szczeliny terenu, gruzowiska ratunkowe, wstrząsy wtórne; dom gracza chronią naprawy (30% kosztu) i wzmocnienia antysejsmiczne
  - `LastNeonPlayerController` — komendy admina Marcusa (`NeonEarthquake Krakow 6.5`, `NeonSeismicStatus`, `NeonQPYShow`, `NeonQPYAddNode Field Seismic 750`, `NeonQPYConflicts`)
  - `LastNeonGameSession` + `LastNeonPlayerState` — sesje multiplayer, travel między regionami, konto i los gracza
  - `UI/` — widgety HUD (status, tracker zadań, minimapa, hotbar) oraz menu:
    Splash (Amazing Legacy), Title (LAST NEON), Login, Settings, Loading
- `neon-core-server/` — rdzeń NEON-a jako serwer (Python, port 8777):
  `python3 neon-core-server/neon_core_server.py`; gra łączy się domyślnie
  z `http://127.0.0.1:8777`, bez serwera działa symulacja lokalna.
  Szczegóły: `neon-core-server/README.md`.
- `Config/` — Lumen, Nanite, Virtual Shadow Maps, tylko poziom, 30 FPS
- `Content/Maps/` — plan mapy Polski Meta Universum
- `docs/UE5_PLAN.md` — plan przeniesienia z bety webowej i roadmapa
- `docs/QBRAIN4D.md` — koncepcja Q-BRAIN 4D: przestrzenny model obliczeniowy 3D/4D NEON-a (czas jako zmienna obliczeniowa t)
- `docs/QPY_SPATIAL.md` — koncepcja QPY SPATIAL: programowanie przestrzenne NEON-a (węzły, pola wpływu, ścieżki i czas Q-BRAIN jako czwarta współrzędna)
- `docs/SELF_CRITICAL_INTELLIGENCE.md` — Self-Critical Intelligence: twierdzenia NEON-a, krytyka, weryfikacja dowodów, poprawki, dziennik błędów i endpointy `/sci/*`
- `docs/METASEED.md` — METASeed: architektura cyfrowego mózgu NEON-a (7 warstw, cykl poznawczy, endpointy `/metaseed/*`)
- `docs/ALGORITHMIC_RESPONSIBILITY.md` — Algorithmic Responsibility: księga decyzji NEON-a (przesłanki, skutki, błędy, korekty, audyt; endpointy `/responsibility/*`)
- `docs/MULTIPLAYER.md` — architektura multiplayer (dedicated server + rdzeń NEON-a), uruchomienie serwera
- `Source/LastNeonServer.Target.cs` — target serwera dedykowanego

## Etapy

1. **Prototyp**: mapa Bielska-Białej, postać, HUD, destrukcja, zapis.
2. **Świat**: cała mapa Polski, lokacje, NPC, zadania, NEON na serwerze.
   Etap 3 dodał: mapę Meta Universum z proceduralnym rozmieszczaniem,
   trzęsienia ziemi (tylko regiony sejsmiczne, od pierwszego dnia;
   dom gracza chronią naprawy i wzmocnienia antysejsmiczne)
   oraz przygotowanie pod multiplayer. Etap 8 dodał Self-Critical
   Intelligence: NEON generuje twierdzenia, krytykuje je, weryfikuje
   dowodami Q-BRAIN/QPY i poprawia błędy przed decyzjami ewolucyjnymi.
3. **Multiplayer**: dedicated server, konta online, synchronizacja świata NEON-a.
4. **Sklepy**: App Store i Google Play (w przyszłości gra tylko po pobraniu ze sklepów).

© Amazing Legacy — twórcy Meta Universum i Last Neon.
