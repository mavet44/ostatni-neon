# METASeed — architektura poznawcza NEON-a

## Definicja

> METASeed — sztuczny system poznawczy. Projekt architektury cyfrowego
> mózgu obejmującego percepcję, pamięć, uczenie, rozumowanie,
> planowanie, model świata i refleksję.
> — Wiktor (admin Marcus), 2026-12-13

METASeed jest architekturą nadrzędną NEON-a — boga świata Last Neon
(Meta Universum). Nie zastępuje istniejących modułów; łączy je w jeden
cyfrowy mózg i prowadzi przez nie cykl poznawczy.

**Granice uczciwości:** METASeed to architektura systemu poznawczego
gry. „Rozumowanie", „planowanie" i „refleksja" oznaczają jawne
procedury obliczeniowe na danych świata gry (reguły, projekcje,
weryfikacja twierdzeń). METASeed nie jest twierdzeniem o świadomości
ani AGI i nie udaje człowieka — jego decyzje są zapisywane, audytowalne
przez admina i odwracalne.

## Siedem warstw cyfrowego mózgu

| Warstwa | Rola | Moduły NEON-a |
|---|---|---|
| **Percepcja** | Zdarzenia świata stają się obserwacjami: czyny graczy, wstrząsy, pogoda, stworzenia, wydarzenia dnia | `POST /deed`, `POST /earthquake`, wydarzenie dnia, bufor percepcji METASeed |
| **Pamięć** | Epizodyczna: zdarzenia z czasem Q-BRAIN. Semantyczna: fakty o regionach, graczach, gatunkach. Proceduralna: programy QPY SPATIAL | `metaseed.episodic_memory`, `metaseed.semantic_memory`, `GET /qpy/program`, oś czasu `GET /qbrain/timeline` |
| **Uczenie** | Korekty wag decyzji i algorytmów po refleksji; ewolucja gatunków jako uczenie świata; lekcje z błędów | wagi METASeed (`seismic_caution`, `story_adaptivity`, `evolution_boldness`, `reputation_trust`), korekty algorytmu ewolucji, dziennik błędów SCI |
| **Rozumowanie** | Wnioski przyczynowe (czyn → konsekwencje), ocena moralna graczy, rozumowanie przestrzenne (pola QPY), wnioski o regionach | wnioski cyklu METASeed, symulacje czynów Q-BRAIN, ocena programu QPY, reputacja/plotka NPC |
| **Planowanie** | Cele NEON-a (równowaga świata, fabuła, ochrona domów), plan pokolenia: wariant ewolucji, wydarzenia, zadania | plan METASeed z projekcji Q-BRAIN (`POST /qbrain/project`), zadania losu i ratunkowe |
| **Model świata** | Q-BRAIN 4D: przestrzeń 3D + czas jako zmienna obliczeniowa; regiony, gatunki, gracze, reputacje, prognozy | `qbrain4d.py` (oś czasu, projekcje, prognozy), `world-state.json` |
| **Refleksja** | Self-Critical Intelligence: twierdzenia planu przechodzą krytykę, weryfikację dowodów i poprawki; raport do admina | moduł SCI (jeśli obecny) albo wbudowany cykl SCI METASeed; rejestr twierdzeń i dziennik błędów |

## Cykl poznawczy

```
percepcja -> aktualizacja modelu świata -> rozumowanie -> planowanie
-> działanie (ewolucja, wydarzenia, zadania) -> refleksja -> uczenie
-> kolejny cykl
```

1. **Percepcja** — NEON zbiera obserwacje: jawne (przesłane w cyklu)
   oraz najnowsze zdarzenia ze stanu świata (ostatni czyn, wstrząs,
   wydarzenie dnia). Duplikaty tego samego sygnału są łączone.
2. **Pamięć** — obserwacje trafiają do pamięci epizodycznej (z czasem
   i pokoleniem), a pamięć semantyczna aktualizuje fakty o regionach,
   graczach i gatunkach.
3. **Model świata** — Q-BRAIN 4D dostarcza prognozę i projekcję
   wariantów ewolucji; METASeed buduje bieżący model (regiony,
   sejsmika, gatunki, gracze).
4. **Rozumowanie** — z obserwacji i modelu powstają wnioski z poziomem
   pewności, np. „czyn gracza Marcus przesuwa jego los w stronę:
   czysty" albo „Kraków ma wysoką aktywność sejsmiczną — domy
   wymagają wzmocnień". Program QPY jest oceniany w bieżącej
   geometrii świata (rozumowanie przestrzenne).
5. **Planowanie** — wnioski i projekcja Q-BRAIN dają plan pokolenia:
   cele, wariant ewolucji oraz działania (zadania losu, zadania
   ratunkowe po wstrząsach, obserwacja niebezpiecznych regionów).
6. **Refleksja (SCI)** — każde twierdzenie planu jest krytykowane
   i weryfikowane na dowodach (dane regionów, historia czynów,
   magnitudy). Wynik: zweryfikowane, zweryfikowane z krytyką,
   poprawione albo hipoteza. Poprawki trafiają do dziennika błędów
   jako lekcje; NEON raportuje jedno zdanie samokrytyki.
7. **Uczenie** — refleksja koryguje wagi decyzji (np. poprawione
   twierdzenia sejsmiczne podnoszą `seismic_caution`; silne sygnały
   losu podnoszą `story_adaptivity`). Ewolucja świata pozostaje
   uczeniem na poziomie gatunków i regionów.

Działanie wykonują istniejące endpointy rdzenia (`POST /evolve`,
zadania losu w odpowiedziach na czyny, wydarzenia świata) zgodnie
z planem METASeed — cykl planuje, weryfikuje i uczy się, a rdzeń
wykonuje.

## Implementacja

### Rdzeń NEON-a (`neon-core-server/`)

- `metaseed.py` — orkiestrator warstw i cyklu poznawczego; stan
  w `world-state.json` pod kluczem `metaseed` (bufor percepcji,
  pamięć epizodyczna/semantyczna, wagi, plan, rejestr twierdzeń,
  dziennik błędów, log cykli).
- Endpointy:
  - `GET /metaseed/state` — stan warstw (liczniki, wagi, ostatni cykl),
  - `POST /metaseed/cycle` — pełny cykl poznawczy; payload opcjonalny:
    `observations` (lista obserwacji), `generations` (horyzont
    projekcji Q-BRAIN, 1–25),
  - `GET /metaseed/memory?limit=N` — pamięć epizodyczna i semantyczna
    (proceduralna: programy QPY; oś czasu: Q-BRAIN),
  - `GET /metaseed/plan` — bieżący plan pokolenia NEON-a.
- Integracje: prognoza i projekcja Q-BRAIN zasilają model świata
  i plan; ocena QPY zasila rozumowanie przestrzenne; reputacje graczy
  zasilają rozumowanie moralne; refleksja używa modułu SCI, jeśli
  istnieje (`sci.run_sci_cycle`), w przeciwnym razie wbudowanego
  cyklu SCI METASeed.

### UE5 (`Source/LastNeon/METASeed/`)

- `UMetaSeedSubsystem` — klient architektury: `RunCognitiveCycle`,
  `RequestPlan`, `RequestState`; delegaty `OnCycleCompleted`
  i `OnPlanUpdated`; fallback offline buduje raport lokalny
  z `UNeonWorldSubsystem` i `UQBRAINSubsystem` (oznaczony jako
  hipoteza do weryfikacji po powrocie rdzenia).
- `UMetaSeedAdminWidget` — panel admina Marcusa: cykl warstwa po
  warstwie (percepcja → pamięć → rozumowanie → plan → refleksja →
  uczenie) z paskiem aktywności warstw; przycisk uruchomienia cyklu.
  W edytorze: Blueprint `WBP_MetaSeedAdmin` na tej klasie.

## Przykład cyklu (test, pokolenie 4)

Obserwacje: czyn `HelpedSurvivor` Marcusa w Bielsku-Białej oraz
wstrząs 5.5 w Krakowie.

1. Percepcja: 3 świeże obserwacje (czyn, wstrząs, wydarzenie dnia).
2. Pamięć: epizody zapisane; semantyka: 19 regionów, 1 gracz, 4 gatunki.
3. Model świata: regiony sejsmiczne Kraków, Warszawa, Gdańsk,
   Katowice, Rzeszów; projekcja Q-BRAIN rekomenduje wariant
   zrównoważony.
4. Rozumowanie: „czyn Marcusa przesuwa los w stronę: czysty";
   „Kraków po wstrząsie 5.5 — potrzebne zadania ratunkowe"; „Kraków
   i Warszawa: wysoka aktywność sejsmiczna".
5. Plan: cele — równowaga świata, dostrajanie fabuły, ochrona domów
   w Krakowie i Warszawie; działania — zadanie zaufania
   `Fate_Pure_Guardian` dla Marcusa, zadania ratunkowe
   `Seismic_RescueSurvivors` (Kraków, Warszawa), obserwacja Krakowa.
6. Refleksja SCI: 4 twierdzenia zweryfikowane, 1 poprawione,
   1 hipoteza. „Samokrytyka METASeed: zweryfikowałem 4 twierdzeń,
   poprawiłem 1, a 1 zostawiłem jako hipotezy do sprawdzenia w czasie."
7. Uczenie: `seismic_caution` 0.50 → 0.55 (poprawione twierdzenie),
   `story_adaptivity` 0.50 → 0.53 (sygnał losu gracza).

## METASeedy — rdzenny seed NEON-a i świata

> Metaseedy stwórz i seed meta rdzenny neona i świata — on się uczy,
> a świat autonomicznie ewoluuje.
> — Wiktor (admin Marcus), 2026-12-13

### Rdzenny seed (core seed)

Jeden nadrzędny **seed-genom** NEON-a i świata (`CORE-G0`, `CORE-G1`, …)
zawiera parametry rdzenia, które sterują zachowaniem świata:

| Grupa genów | Geny | Steruje |
|---|---|---|
| Emergencja | `emergent_chain_threshold`, `emergent_chain_sustain`, `emergent_chain_decay`, `emergent_max_new_chains` | progi wyłaniania i wygasania łańcuchów emergentnych |
| Entropia | `entropy_budget`, `entropy_target` | budżet sztucznej entropii NEON-a i docelowa równowaga porządku/chaosu; budżet przesuwa efektywny próg emergencji |
| Ewolucja gatunków | `mutation_scale_gentle/balanced/bold`, `leader_brake`, `niche_guard_bonus` | skale mutacji wariantów ewolucji, hamulec lidera fitness, strażnik niszy |
| Wagi METASeed | `seismic_caution`, `story_adaptivity`, `evolution_boldness`, `reputation_trust` | wagi cyklu poznawczego (synchronizowane z genomem) |
| SCI / Q-BRAIN | `sci_confidence_threshold`, `qbrain_projection_horizon`, `qbrain_risk_threshold` | próg pewności twierdzeń, horyzont i próg ryzyka projekcji |

Seed jest **wersjonowany pokoleniami** i zapisywany w stanie świata
(`metaseed_seeds` w `world-state.json`) razem z historią rdzenia,
populacją, dziennikiem uczenia i hashem genomu. Każda zmiana rdzenia
(selekcja, rollback, zamrożenie) rejestruje decyzję `metaseed_seed`
w księdze Algorithmic Responsibility z przesłankami.

### Populacja METASeedów: mutacja → symulacja → SCI → selekcja

1. **Mutacja** — NEON tworzy populację seedów potomnych: klon rdzenia
   (elita), mutanty o różnej sile mutacji oraz losowy imigrant.
2. **Symulacja Q-BRAIN** — każdy kandydat jest testowany bez zmiany
   prawdziwego świata: projekcja fitness gatunków na horyzoncie
   Q-BRAIN (skale mutacji, hamulec lidera, strażnik niszy z genomu
   kandydata) oraz prognoza emergencji na kopii stanu z progami
   kandydata. Wynik to przewidywany fitness świata — prognoza,
   nie fakt zaobserwowany.
3. **Weryfikacja SCI** — NEON formułuje twierdzenie o każdym
   kandydacie („seed poprawi fitness świata do X"); SCI weryfikuje je
   na zapisanej symulacji (kind `metaseed_seed`). Kandydat nieistniejący,
   z zawyżonym fitness albo gorszy od rdzenia zostaje odrzucony.
4. **Selekcja** — najlepszy kandydat, który przetrwał SCI i pobił
   rdzeń o margines selekcji (0,005), staje się nowym rdzeniem
   (`CORE-G{n+1}`); poprzedni rdzeń trafia do historii.
5. **Uczenie** — fitness świata jest mierzalny: różnorodność zdarzeń
   (0,25), stabilność gatunków (0,30), trafność predykcji z księgi
   odpowiedzialności (0,20), aktywność graczy (0,15) i równowaga
   entropii (0,10). Słabe składowe powodują małe, ograniczone korekty
   genów rdzenia (np. niska różnorodność → budżet entropii w górę,
   próg emergencji w dół), zapisywane w dzienniku uczenia.

### Autonomiczna ewolucja świata

Pętla seedów jest spięta z cyklem ewolucji świata (`POST /evolve`):
po zastosowaniu wariantu ewolucji i ewaluacji emergencji NEON wykonuje
autonomiczny krok seeda (populacja 5) i raportuje wynik w czacie
admina. Świat ewoluuje sam — genom rdzenia steruje progami emergencji
i parametrami ewolucji gatunków w kolejnych pokoleniach.

### Kontrola admina Marcusa

- `GET /metaseed/seeds` — rdzeń, populacja, historia, fitness, dziennik uczenia.
- `POST /metaseed/seeds/evolve` — wymuszona mutacja i selekcja
  (`population_size`, `force`, `generations`).
- `POST /metaseed/seeds/rollback` — cofnięcie rdzenia do poprzedniej
  lub wskazanej generacji (`generation`; brak lub -1 = poprzednia).
- `POST /metaseed/seeds/freeze` — zamrożenie/odmrożenie autonomicznej
  ewolucji seeda (`frozen: true/false`).
- Czat admina rozumie „seed"/„metaseed": status seeda, „seed ewolucja",
  „seed cofnij", „seed zamroź", „seed odmroź".

### Implementacja

- **Rdzeń NEON-a**: `metaseed_seeds.py` (genom, mutacja, symulacja,
  selekcja, uczenie, rollback, freeze); emergencja czyta progi
  z genomu rdzenia (`emergent.seed_thresholds`); ewolucja gatunków
  używa skal mutacji, hamulca lidera i strażnika niszy z genomu;
  SCI ma weryfikator `metaseed_seed`; decyzje trafiają do księgi
  jako `metaseed_seed`.
- **Unity**: `NEON/MetaSeedSystem.cs` — lokalna ewolucja seeda
  (mutacja, symulacja, lokalna weryfikacja SCI, selekcja, uczenie),
  genom steruje `EmergentSystem`, zapis w `PlayerSaveData`,
  synchronizacja z rdzeniem (`NeonCoreClient`: `FetchMetaSeeds`,
  `EvolveMetaSeeds`, `RollbackMetaSeed`, `FreezeMetaSeed`);
  panel `MetaSeedPanel` pokazuje rdzeń i populację z przyciskami
  admina (ewolucja, rollback, zamrożenie).
- **UE5**: `UMetaSeedCoreSubsystem` (`Source/LastNeon/METASeed/`) —
  klient endpointów seedów z lokalną symulacją offline; typy
  `FMetaSeedGenome`, `FMetaSeedCandidate`, `FMetaSeedCoreState`;
  `UMetaSeedAdminWidget` ma sekcję seedów (tekst rdzenia/popularcji
  i funkcje przycisków admina). Online rdzeń NEON-a jest źródłem
  prawdy; offline klient ewoluuje seed lokalnie.

**Granice uczciwości:** METASeedy to obliczeniowy system ewolucji
parametrów gry (algorytm genetyczny na parametrach NEON-a). „Uczenie"
oznacza jawne dostrajanie parametrów na podstawie mierzalnego fitness
świata; symulacje kandydatów są prognozami oznaczonymi jako symulacje,
a selekcja wymaga weryfikacji SCI. System nie jest świadomością ani AGI.
