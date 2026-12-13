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
| Mapa | WorldMapSubsystem (19 regionów, 32 drogi) | **Archipelag**: WorldMap + ArchipelagoData (7 wysp, 19 portów, 22 trasy morskie, 3 mosty, 15 dróg lądowych) + TerrainBiomes + ProceduralWorldGenerator (patrz docs/ARCHIPELAGO.md) |
| Podróże morskie | — (nowość Unity) | BoatTravel (tratwa/żaglowa/neonowa, burze, plaże, wrak) + pływanie/nurkowanie (PlayerController) |
| Broń | — (nowość Unity) | WeaponSystem (biała/dystansowa/magiczna, amunicja, żywioły, ulepszenia 0–5) + PoisonSystem (trucizny) |
| Wolność zabijania | — (nowość Unity) | NPCController/NpcDeathConsequences (każdy NPC/stworzenie śmiertelne; puste domy, zamknięte sklepy, żałoba, nagrody, zadania) |
| Karma NEON-a | ResponsibilitySubsystem (częściowo) | KarmaSystem (los ≠ karma; powroty konsekwencji w czasie, księga karmy, portale/pogoda/morze/loot) |
| Kariery i kontrakty | — (nowość Unity) | ContractSystem (łowca nagród vs płatny zabójca, tablice ogłoszeń, Gildia Cieni, rangi, pojmanie żywcem) |
| Trzęsienia | SeismicSubsystem | SeismicSystem (tylko regiony sejsmiczne, od startu) |
| Pogoda/czas | WeatherSubsystem + czas rzeczywisty | WeatherSystem + DayNightCycle |
| Stworzenia | Creatures AI | NeonWolfAI, RuneFirefly, RustGolemAI, RuneCrowAI (NavMeshAgent) |
| NPC | NPCPsychology + Reputation | NPCPsychology, NPCController, ReputationSystem (plotka w czasie) |
| NEON | NeonWorldSubsystem + neon-core-server | NeonCoreClient (HTTP 127.0.0.1:8777, fallback offline) |
| Q-BRAIN 4D | QBRAINSubsystem | QBRAINPanel + endpointy /qbrain/* |
| QPY SPATIAL | SpatialProgramSubsystem | QPYVisualizer (węzły/pola/ścieżki) |
| SCI | SCIWidget | SCIPanel |
| METASeed | MetaSeedSubsystem + MetaSeedSystem (METASeedy: rdzenny seed, populacja, selekcja, rollback/freeze) | MetaSeedPanel (7 warstw + sekcja seedów) |
| Odpowiedzialność | ResponsibilitySubsystem | ResponsibilityPanel (księga decyzji) |
| Rozkład ciał | — (nowość Unity) | CorpseSystem + Corpse (30 min–3 h czasu gry) |
| HUD/menu | UMG | HUD, Splash/Title/Login/Settings/Loading (UI monochromatyczne) |
| Grafika | Lumen/Nanite | URP: PBR HD, Bloom, ACES, woda, cząsteczki, QualityManager |

## Etap: archipelag wysp (przebudowa mapy)
Świat nie jest już jedną wyspą ze wszystkimi miastami: 19 regionów leży na **7 wyspach** (Południowa: Bielsko-Biała, Katowice, Kraków, Rzeszów; Centralna: Łódź, Warszawa; Zachodnia: Opole, Wrocław, Zielona Góra, Poznań, Gorzów; Północna: Szczecin, Bydgoszcz, Toruń, Gdańsk; Jezior: Olsztyn; Puszczy: Białystok; Wschodnia: Kielce, Lublin), rozdzielonych morzem (cieśniny ~150 m–kilka km). Porty w każdym regionie, 22 trasy morskie (czas od odległości i pogody), 3 mosty (A4, Wisły Południowej, Mazurski), drogi tylko wewnątrz wysp, portale NEON-a rzadką alternatywą. Generator wysp: wybrzeża, plaże, klify, zatoki, dno ze skarbami, wodospady; morze z falami i odbiciami. Minimapa pokazuje wyspy, morze, porty i trasy (lokalna + przegląd M). Sejsmika per region jak dotąd — Bielsko-Biała i Wrocław w pełni bezpieczne także na wyspach częściowo sejsmicznych. Pełne dane: `docs/ARCHIPELAGO.md`. Skala: zwiedzenie archipelagu ~5 h.

## System broni
Broń biała (topory, maczety, włócznie, młoty), dystansowa (łuki, kusze, broń palna postapo ze złomu) i magiczna/runy (kostury runiczne, artefakt Serce Neonu) — `WeaponSystem` (13 broni). Crafting broni i amunicji (strzały/bełty/naboje — crafting i zużycie), ulepszenia 0–5 (+12% obrażeń/poziom; materiały: złom, drewno, runy, odłamki neonu; od poziomu 3 nasycenie żywiołem), trwałość i naprawy. Żywioły: ogień podpala, woda spowalnia/moczy (i gasi ogień), neon rani magicznie i świeci (`StatusEffectReceiver`). Integracja z klasami: Łowca łuki/włócznia, Wojownik broń biała, Runomanta runy/kostury, Technik broń palna/młot — bonus klasy +25% obrażeń i szybszy atak, bez twardych blokad (obca klasa płaci więcej many za magię). Hotbar: kółko myszy przełącza bronie; HUD pokazuje broń, amunicję i żywioł. Recepty w `Crafting` (wyniki trafiają do WeaponSystem/PoisonSystem); amunicja także w sklepach (Market).

## Pełna wolność zabijania
Gracz może zabić **każdego NPC i każde stworzenie** — brak nietykalnych NPC (handlarze, medycy, starsi, świetliki i kruki też są śmiertelne; Echo może zostać wyłączona i reaktywowana przez NEON-a). Konsekwencje śmierci NPC (`NpcDeathConsequences`): puste domy, zamknięte sklepy (brak handlarza = brak rynku w miejscu, także po pojmaniu), żałoba bliskich (emocje, wrogość, dialogi żałoby), plotka i reputacja, nagrody za głowę, zadania zlecającego przepadają lub zmieniają się w odkupienie (NEON dostraja fabułę). Ciała NPC podlegają rozkładowi 30 min–3 h jak inne ciała. Zabójstwo niewinnego = ciężki czyn winny (−25); zabójstwo w samoobronie (NPC atakował gracza) = −3; trucizna = −22. Ciche zabójstwo bez świadków nie zostawia plotki, ale NEON jako karma zna prawdę.

## Karma NEON-a
**NEON jest karmą**: los = kim jesteś (FateSystem, moralność −100..100), karma = co do ciebie wraca (`KarmaSystem`, osobny bilans −100..100). Każdy czyn odkłada się w księdze karmy i wraca po czasie (Q-BRAIN: konsekwencje odroczone i proporcjonalne — większy czyn wraca później, ale mocniej). Zła karma: łowcy nagród, wrogość NPC, zamknięte portale (karma ≤ −40), burze, agresja stworzeń, pech w lootach. Dobra karma: błogosławieństwa NEON-a (leczenie/mana), bezpieczne podróże morskie, lepsze wydarzenia, zaufanie NPC, lepszy loot. NEON komentuje karmę głosem (zapowiedzi powrotu). Integracja: FateSystem (każdy czyn → karma), reputacja NPC, pogoda (karma nagina burze), podróże morskie (stan morza), portale, loot, księga decyzji (decyzje karmiczne zapisywane w ResponsibilityPanel i do NEON core).

## Kariery i kontrakty
- **Łowca nagród**: kontrakty na winnych (NPC z listami gończymi; gracze z nagrodą są celem łowców NPC), tablice ogłoszeń w portach, nagrody (złom, artefakty), reputacja i rangi łowcy (Nowicjusz → Legenda NEON-a; trudniejsze kontrakty za rangę), dobra karma za polowanie na winnych. Pojmanie żywcem (osłabiony cel + lina, dostawa do portu; klawisze G/H): ×1,5 nagrody i lepsza karma. Błędne zabójstwo niewinnego: zła karma i −40 reputacji łowcy.
- **Płatny zabójca**: tajne kontrakty Gildii Cieni (ukryte siedziby na każdej wyspie, rangi Cień → Nocny Mistrz), ciche zabójstwa (skradanie Ctrl/C, atak z ukrycia ×2,5, brak świadków = brak plotki), trucizny (crafting, zatruwanie broni i jedzenia NPC — X), zła karma za kontrakty (NEON widzi prawdę bez świadków). Ryzyko: wykrycie = nagroda za głowę zabójcy i łowcy na tropie; gildia chroni swoich (kryjówki blokują polowanie, fałszywa tożsamość zdejmuje nagrodę za złom).
- **System kontraktów** (`ContractSystem`): generowanie (winni NPC, zlecenia gildii), tablice i kontakty gildii, przyjmowanie/porzucanie (max 3 aktywne), weryfikacja (ciało/rozklad, świadkowie, prawda NEON-a w rejestrze śmierci), wypłaty, reputacja kariery. Ścieżki przeciwstawne: zmiana przez odkupienie (zabójca → łowca; gildia ściga zdrajcę) albo dołączenie do gildii (łowca traci reputację). Łowcy szanowani przez sprawiedliwych NPC; znani zabójcy budzą strach. Kontrakty zapisywane w księdze decyzji NEON-a.

## Art direction: cyfrowy świat natury, deszczu i wody
Natura dominuje (gęste lasy, miasta wyspami cywilizacji, ruiny porośnięte zielenią), częsty deszcz (mżawka/deszcz/burze dominują w cyklu), mokre powierzchnie i kałuże z odbiciami, mgła nad wodą o świcie, woda jako żywioł przewodni (morze, rzeki, jeziora, wodospady, pływanie/nurkowanie, mokry gracz). **Kod jak wzory atomów**: QPY jako atomy (jądro + orbity elektronów), pola jako chmury prawdopodobieństwa, krawędzie jako wiązania molekularne; panele NEON-a z atomowymi ornamentami (monochromatyczne UI). Szczegóły: `docs/ART_DIRECTION.md`.

## NEON core server
Wspólny z projektem UE5: `../ue5/neon-core-server/neon_core_server.py` (port 8777). Unity łączy się przez NeonCoreClient; offline działa fallback lokalny.

## Kroki w edytorze
1. Otwórz projekt w Unity Hub (2022.3 LTS), poczekaj na import pakietów.
2. Utwórz URP Pipeline Asset i przypisz (patrz Assets/Settings/README.md).
3. Utwórz sceny Boot/MainMenu/Poland_MetaUniversum (patrz Assets/Scenes/README.md).
4. Zbuduj prefaby: Player (PlayerController+CameraRig+komponenty; WeaponSystem/PoisonSystem/BoatTravel GameManager dodaje automatycznie, jeśli brak), NPC (NPCPsychology: ustaw closeNpcIds dla rodzin), stworzenia, budynki, ciała (Corpse), portale. Kryjówki gildii: obiekty z GuildContactInteractable w pozycjach ContractSystem.Hideouts.
5. Wypiecz NavMesh per wyspa (morze bez NavMesha; łodzie i pływanie poza NavMeshem); dodaj Volume z PostProcessingSetup (profil DarkBrutalist).
6. Build WebGL: File → Build Settings → WebGL → Build (kompresja Brotli/Gzip).

## Bezpieczeństwo admina
Logowanie admina jest ukryte (długie przytrzymanie logo → kod admina). Panele NEON-a i opcje admina widoczne wyłącznie po zalogowaniu admina. Kod admina przechowywany jako hash SHA-256 z solą (AdminAccess), ustalany przy pierwszym użyciu.

## Autorskie szlify
- NeonVoice (głos NEON-a), EchoPersonality (osobowość Echo), Secrets (easter eggi), TutorialDirector (nauka przez grę), MenuTransitions (przejścia menu), LivingWorld (żywy świat: ambience i wydarzenia tła).
- Rozkład ciał: CorpseSystem + Corpse (30 min–3 h czasu gry; świeże → rozkład → szczątki → zniknięcie; padlinożercy; pochówek = czyn czysty; ograbienie przy świadkach = czyn winny).
- Ukryte logowanie admina: AdminAccess + HiddenAdminLogin (długie przytrzymanie logo → kod admina); panele NEON-a pod AdminGate.
- Sekwencja startu: Amazing Legacy (BETA) → LAST NEON → tytuł/logowanie.

## Warstwa emergentna NEON-a (2026-12-13)

Decyzja Marcusa: świat ma być emergentny — zachowania wyłaniają się z interakcji systemów, nie ze skryptów. `Assets/Scripts/NEON/EmergentSystem.cs`: 10 reguł mnożących sygnały pogody × stworzeń × karmy × sejsmiki × gospodarki × plotki (te same co rdzeń NEON-a i UE5); łańcuchy rodzą się powyżej progu 0,35, wzmacniają i wygasają ze stanem świata. Integracja: WeatherSystem, KarmaSystem, SeismicSystem, WorldMap, ReputationSystem; konsumenci: agresja wilków (NeonWolfAI), ceny (Market), tempo plotek (ReputationSystem), bonus many. Zapis łańcuchów w PlayerSaveData; synchronizacja z rdzeniem przez NeonCoreClient (FetchEmergent / ReportEmergentEvaluation). Szczegóły: `ue5/docs/EMERGENT.md`.
