# Last Neon — plan Unity

## Silnik
Unity 2022.3 LTS + URP 14. Buildy: WebGL (beta do testów w przeglądarce), Android/iOS (przyszłość: Google Play / App Store). Kompilacja wymaga edytora Unity na komputerze lub w chmurze; projekt jest budowany „najpierw kod, kompilacja później" (Wiktor nie ma komputera — beta webowa pozostaje platformą testową).

## Mapowanie systemów UE5 → Unity
| System | UE5 | Unity |
|---|---|---|
| Postać i kamery | LastNeonCharacter (3 kamery) | PlayerController + CameraRig (C: FPP/TPP/izo) |
| Survival | SurvivalComponent | SurvivalStats |
| Progresja/klasy | ProgressionComponent | Progression (XP 100·L^1.6, dual class 60+, Marcus admin) |
| Los/moralność | FateComponent | FateSystem (−100..100) |
| Destrukcja | DestructionComponent | Destruction (zasoby bez XP) |
| Budowanie | BuildingComponent | BuildingSystem (naprawa 30%, wzmocnienia 0–3) |
| Mapa | WorldMapSubsystem (19 regionów, 32 drogi) | WorldMap + TerrainBiomes + ProceduralWorldGenerator |
| Trzęsienia | SeismicSubsystem | SeismicSystem (tylko regiony sejsmiczne, od startu) |
| Pogoda/czas | WeatherSubsystem + czas rzeczywisty | WeatherSystem + DayNightCycle |
| Stworzenia | Creatures AI | NeonWolfAI, RuneFirefly, RustGolemAI, RuneCrowAI (NavMeshAgent) |
| NPC | NPCPsychology + Reputation | NPCPsychology, NPCController, ReputationSystem (plotka w czasie) |
| NEON | NeonWorldSubsystem + neon-core-server | NeonCoreClient (HTTP 127.0.0.1:8777, fallback offline) |
| Q-BRAIN 4D | QBRAINSubsystem | QBRAINPanel + endpointy /qbrain/* |
| QPY SPATIAL | SpatialProgramSubsystem | QPYVisualizer (węzły/pola/ścieżki) |
| SCI | SCIWidget | SCIPanel |
| METASeed | MetaSeedSubsystem | MetaSeedPanel (7 warstw) |
| Odpowiedzialność | ResponsibilitySubsystem | ResponsibilityPanel (księga decyzji) |
| Rozkład ciał | — (nowość Unity) | CorpseSystem + Corpse (30 min–3 h czasu gry) |
| HUD/menu | UMG | HUD, Splash/Title/Login/Settings/Loading (UI monochromatyczne) |
| Grafika | Lumen/Nanite | URP: PBR HD, Bloom, ACES, woda, cząsteczki, QualityManager |

## NEON core server
Wspólny z projektem UE5: `../ue5/neon-core-server/neon_core_server.py` (port 8777). Unity łączy się przez NeonCoreClient; offline działa fallback lokalny.

## Kroki w edytorze
1. Otwórz projekt w Unity Hub (2022.3 LTS), poczekaj na import pakietów.
2. Utwórz URP Pipeline Asset i przypisz (patrz Assets/Settings/README.md).
3. Utwórz sceny Boot/MainMenu/Poland_MetaUniversum (patrz Assets/Scenes/README.md).
4. Zbuduj prefaby: Player (PlayerController+CameraRig+komponenty), NPC, stworzenia, budynki, ciała (Corpse), portale.
5. Wypiecz NavMesh dla świata; dodaj Volume z PostProcessingSetup (profil DarkBrutalist).
6. Build WebGL: File → Build Settings → WebGL → Build (kompresja Brotli/Gzip).

## Bezpieczeństwo admina
Logowanie admina jest ukryte (długie przytrzymanie logo → kod admina). Panele NEON-a i opcje admina widoczne wyłącznie po zalogowaniu admina. Kod admina przechowywany jako hash SHA-256 z solą (AdminAccess), ustalany przy pierwszym użyciu.

## Autorskie szlify
- NeonVoice (głos NEON-a), EchoPersonality (osobowość Echo), Secrets (easter eggi), TutorialDirector (nauka przez grę), MenuTransitions (przejścia menu), LivingWorld (żywy świat: ambience i wydarzenia tła).
- Rozkład ciał: CorpseSystem + Corpse (30 min–3 h czasu gry; świeże → rozkład → szczątki → zniknięcie; padlinożercy; pochówek = czyn czysty; ograbienie przy świadkach = czyn winny).
- Ukryte logowanie admina: AdminAccess + HiddenAdminLogin (długie przytrzymanie logo → kod admina); panele NEON-a pod AdminGate.
- Sekwencja startu: Amazing Legacy (BETA) → LAST NEON → tytuł/logowanie.
