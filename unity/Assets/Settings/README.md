# Ustawienia URP — Last Neon

## Pipeline
- URP 14 (Unity 2022.3 LTS): utwórz `LastNeon_URP_Pipeline.asset` (Create → Rendering → URP Asset (with Universal Renderer)) i przypisz w GraphicsSettings oraz QualitySettings (Low/Medium/High/Ultra).
- HDR: włączony; MSAA wg poziomu jakości (0/2/4/8); cienie: cascades 1/2/4/4, odległość 40/70/110/160 m.

## Post-processing
Volume globalny konfigurowany w kodzie (`PostProcessingSetup`): Bloom (poświata neonów), Tonemapping ACES, Vignette, Film Grain, Color Adjustments. Profil startowy DarkBrutalist: mgła wykładnicza, ciemne niebo, niskie światło otoczenia, mocny kontrast neonów.

## Materiały
URP Lit PBR z proceduralnymi teksturami HD (`TextureGenerator` + `MaterialLibrary`): brutalistyczny beton, rdzawe zbrojenia, hologramy, linie neonowe, żarzące się pęknięcia, woda z odbiciami (ReflectionProbe).
