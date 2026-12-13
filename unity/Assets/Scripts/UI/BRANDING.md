# LAST NEON — zasady brandingu (Amazing Legacy)

## Logo (oryginalny projekt Amazing Legacy)

Kierunek artystyczny: **futurystyczny brutalizm** — posępny, monumentalny,
ciężki. Logo ma wyglądać jak czarny blok betonu z przyszłości, rozcięty
światłem.

- Znak: ciężki geometryczny monolit — gruby, ciemny krąg (przerwany krąg
  runiczny) przecięty jedną neonową szczeliną w kształcie litery **N**
  (dwie pionowe kreski połączone ukośną rysą). Masywny, zwietrzały,
  przytłaczający.
- Logo gry: monolit + napis **LAST NEON** ciężkim, geometrycznym krojem
  o szerokim trackingu.
- Logo studia: monolit + napis **AMAZING LEGACY**.
- Układ: monolit centralnie na czerni, nieruchomy i dominujący; napis pod
  nim; dużo pustej, ciemnej przestrzeni wokół (brutalistyczna oszczędność).
- W monochromatycznym UI neonowa szczelina świeci na biało na niemal
  czarnym kamieniu; grafika świata 3D pozostaje kolorowa i żywiołowa.
- Logo jest w pełni oryginalne — bez nawiązań do Once Human ani innych gier:
  monolitowy krąg, szczelina N i układ napisu to autorska kompozycja
  Amazing Legacy.

## Ekran splash / wczytywania

- Pokazuje **tylko** logo Amazing Legacy i napis **BETA**.
- Bez tekstu o twórcach (bez informacji o człowieku i sztucznej inteligencji).

## Interfejs (UI)

- Przezroczysty i bez kolorów: neutralny monochromatyczny UI.
- Dozwolone wyłącznie: biel, czerń i szarości; panele półprzezroczyste
  (czarne z alpha), tekst jasny i czytelny na ciemnym tle.
- Dotyczy: HUD (paski, minimapa, hotbar, tracker), ekranu tytułowego,
  logowania, ustawień, ładowania oraz wszystkich paneli NEON
  (Q-BRAIN, SCI, METASeed, Odpowiedzialność).
- Grafika świata 3D (stworzenia, efekty, struktury QPY w świecie) pozostaje
  kolorowa — monochromatyczny jest tylko interfejs 2D.

## Implementacja

- Paleta i helper: `Branding.cs` (`Branding.ApplyMonochrome`).
- Splash: `SplashScreen.cs` (tylko logo + BETA).
- Tytuł: `TitleScreen.cs` (znak N w kręgu + LAST NEON).
