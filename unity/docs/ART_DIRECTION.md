# Last Neon — kierunek artystyczny: cyfrowy świat natury, deszczu i wody

Wizja Wiktora: **natura dominuje, kod jak wzory atomów**. Świat ma wyglądać jak żywy, mokry ekosystem, w którym miasta są wyspami cywilizacji w morzu zieleni i wody, a technologia NEON-a rysuje się wzorami atomów.

## Natura dominuje

- Gęste lasy i puszcza (zwiększone gęstości biomów i roślinności), rzeki wyspowe, jeziora Mazur, morze archipelagu.
- Brutalistyczne ruiny porastają roślinnością (ruiny rzadsze niż las; roślinność wchodzi w miasta).
- Miasta to wyspy cywilizacji w morzu zieleni i wody — dosłownie: 7 wysp archipelagu (patrz `docs/ARCHIPELAGO.md`).

## Częsty deszcz i mokry świat

- Pogoda deszczowa dominuje w cyklu: bezchmurnie 25%, mżawka 20%, deszcz 35%, burza neonowa 12% (`WeatherSystem`, deterministycznie z daty; karma NEON-a nagina szanse burzy).
- Mokre powierzchnie: `MaterialLibrary.SetWetness` — kamień/drewno/beton ciemnieją i zyskują gładkość (odbicia) po deszczu; kałuże z odbiciami (`WaterSystem.CreatePuddle`, poziom z pogody).
- Krople deszczu w cząsteczkach (emisja wg natężenia: mżawka/deszcz/burza), mgła nad wodą o świcie i w burzach neonowych (`RenderSettings.fog`).
- Mokry gracz: po wyjściu z wody zimno przy niskiej temperaturze, ognisko suszy szybciej.

## Woda jako żywioł przewodni

- Morze między wyspami z falami i odbiciami (ReflectionProbe), rzeki, jeziora, wodospady w górach, strumienie.
- Pływanie i nurkowanie (zasoby/skarby pod wodą na dnie morza), żegluga łodzią, lądowanie na plażach.
- Stan morza zależy od pogody i karmy: dobra karma = łagodne morze, zła = burze.

## Kod jak wzory atomów (QPY SPATIAL)

- **Węzły QPY = atomy**: jądro (świecąca kula) + orbity elektronów (3 pierścienie orbitalne pod kątami, krążące elektrony — atomowe cząstki wokół węzłów).
- **Pola wpływu = chmury atomowe**: półprzezroczyste chmury prawdopodobieństwa (dwie powłoki, pulsowanie skali i gęstości).
- **Krawędzie = wiązania molekularne**: pojedyncze/podwójne/potrójne wiązania wg siły (odległości) połączenia.
- **Panele NEON-a** (Q-BRAIN/SCI/METASeed/karma/kontrakty): motyw wzorów atomów — `Branding.GetAtomPatternSprite` (jądra, orbitale, siatka molekularna) jako ornament na przezroczystym monochromatycznym UI. Zasada brandingu bez zmian: UI monochromatyczne, świat 3D kolorowy.

Implementacja: `QPYVisualizer` (atomy/orbity/elektrony/chmury/wiązania), `Branding.ApplyAtomPattern` (panele), `WeatherSystem` (deszcz/mokro/mgła), `MaterialLibrary` (mokre materiały), `WaterSystem` (fale/odbicia/kałuże/wodospady), `TerrainBiomes` (gęste biomy, wybrzeża).
