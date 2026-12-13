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
   i Blueprinty widgetów HUD (`WBP_StatusBar`, `WBP_QuestTracker`, `WBP_Minimap`, `WBP_Hotbar`)
   oparte o klasy C++ z folderu `Source/LastNeon/UI`.
5. Utwórz Blueprint postaci `BP_LastNeonCharacter` (rodzic: `LastNeonCharacter`),
   dodaj mesh postaci i animacje; ustaw go jako Default Pawn w GameMode mapy.
6. Play (PIE) — gra startuje w poziomie, 30 FPS, z kontem lokalnym bety.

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
  - `PlayerAccountSubsystem` — konta graczy, admin Marcus, zapis postępu
  - `LastNeonSaveGame` — zapis postępu konta
  - `EchoCompanionActor` — Echo Technomanta (tylko wersja administracyjna)
  - `UI/` — widgety HUD: status, tracker zadań, minimapa, hotbar
- `Config/` — Lumen, Nanite, Virtual Shadow Maps, tylko poziom, 30 FPS
- `Content/Maps/` — plan mapy Polski Meta Universum
- `docs/UE5_PLAN.md` — plan przeniesienia z bety webowej i roadmapa

## Etapy

1. **Prototyp**: mapa Bielska-Białej, postać, HUD, destrukcja, zapis.
2. **Świat**: cała mapa Polski, lokacje, NPC, zadania, NEON na serwerze.
3. **Multiplayer**: dedicated server, konta online, synchronizacja świata NEON-a.
4. **Sklepy**: App Store i Google Play (w przyszłości gra tylko po pobraniu ze sklepów).

© Amazing Legacy — twórcy Meta Universum i Last Neon.
