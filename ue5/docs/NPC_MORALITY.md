# NPC a moralność gracza — model psychologii i reputacji (etap 7)

Decyzja admina Marcusa (2026-12-13, dosłownie): „I niech empc ty reagują
na to czy ktoś jest niewinny lub neutralny czyli czysty oraz na winnego
według moralności i psychologi".

## Zasada naczelna: prawda NEON-a vs reputacja NPC

- **NEON zna prawdę.** Rdzeń NEON-a rejestruje każdy czyn gracza
  (`POST /deed`) i prowadzi prawdziwą moralność −100..100 oraz ścieżkę
  losu: czysty (≥ +30), neutralny, winny (≤ −30) — reguły z
  `FateComponent`.
- **NPC znają tylko reputację.** Każdy NPC buduje własną ocenę gracza
  z tego, co sam widział, i z plotek, które do niego dotarły. Oceny
  różnych NPC różnią się między sobą.
- **Rozjazd prawdy i reputacji jest mechaniką gry.** Gracz winny, którego
  czynów nikt nie widział, uchodzi wśród NPC za czystego — dopóki plotka
  nie dotrze. Gracz czysty, o którym krąży zła plotka, może być
  traktowany jak winny, dopóki czyny nie odbudują reputacji.

## Psychologia NPC

Każdy NPC ma osobowość, emocje i pamięć (`NPCPsychologyComponent`):

- **Osobowość** (0..1): odwaga, empatia, chciwość, lojalność,
  strachliwość, sprawiedliwość. Generowana deterministycznie z ID NPC,
  z presetami ról: strażnik (sprawiedliwość i odwaga), łowca nagród
  (odwaga, niska empatia), handlarz (chciwość), medyk (empatia),
  starszy obozu (sprawiedliwość i lojalność), ocalały (losowa).
- **Emocje** (0..1, dynamiczne): strach, zaufanie, gniew, wdzięczność.
  Widziana krzywda podnosi strach i gniew; widziana pomoc — zaufanie
  i wdzięczność. Emocje zanikają ku poziomowi bazowemu osobowości.
- **Pamięć czynów**: każdy zapamiętany czyn ma wagę, źródło (widziany
  osobiście albo zasłyszany), region i czas. Pamięć zanika w czasie:
  czyn widziany osobiście waży pełną wagą i zanika wolno (stała 90 dni),
  plotka waży mniej i zanika szybciej (30 dni). Czas jest tu zmienną
  obliczeniową modelu Q-BRAIN 4D — wiek wspomnienia liczy się od czasu
  zdarzenia, a nie od liczby kroków symulacji.

**Ocena moralna per NPC** = suma wkładów pamięci (widziane ×2,2,
plotki ×1,3, przycięte do −100..100) → postrzegana ścieżka losu
i pewność oceny (confidence), rosnąca z liczbą osobiście widzianych
czynów.

## Reakcje według moralności i psychologii

| Postrzegana ścieżka | Reakcja bazowa | Modyfikacje osobowości |
|---|---|---|
| Czysty (niewinny) | zaufanie, pomoc, rabaty, schronienie, zadania zaufania | empatyczny NPC pomaga w potrzebie i oferuje schronienie; starszy powierza zadanie zaufania; handlarz daje rabat (cena ×0,8–0,9) |
| Neutralny | ostrożna uprzejmość, standardowe ceny | handlarz handluje normalnie; strachliwy trzyma dystans do czasu poznania |
| Winny | strach i unikanie, odmowa handlu albo ceny ×1,6, zamykanie drzwi | odważny i sprawiedliwy konfrontuje („Stój! Ludzie widzieli, co zrobiłeś."); lojalny alarmuje strażników; chciwy handlarz handluje drożej zamiast odmawiać; strachliwy ucieka; łowca nagród poluje przy aktywnej nagrodzie; empatyczny oferuje zadanie odkupienia |

Reakcje widać w zachowaniu (stany AI: praca, rozmowa, pomoc, ucieczka,
alarm, konfrontacja, obrona, polowanie), gestach (ukłon, cofnięcie się,
wskazanie strażnikom, podniesione ręce) i dialogach — kwestie różnią
się dla czystego, neutralnego i winnego gracza.

Ceny rynkowe wynikają teraz z oceny konkretnego handlarza, a nie tylko
z globalnego losu gracza (`MarketComponent` pyta psychologię NPC;
bez niej obowiązuje dotychczasowy mnożnik losu).

## Reputacja i plotka

- **Świadkowie.** Czyn gracza widzą NPC w promieniu 30 m z linią wzroku.
  Świadek osobisty zapamiętuje czyn z pełną wagą i zgłasza go rdzeniowi
  NEON-a (`POST /witness`).
- **Plotka.** Czyn ze świadkami rodzi plotkę: po 0,25 dnia dociera do
  NPC regionu pochodzenia (siła ×0,6), potem co dzień do regionów
  sąsiednich (siła ×0,55 na skok, maks. 3 skoki). Plotka zniekształca:
  złe wieści rosną (×1,15), dobre bledną (×0,9). Czas propagacji jest
  zmienną modelu Q-BRAIN 4D; w becie jeden skok plotki to 2 minuty
  czasu sesji, docelowo godziny czasu świata.
- **Nagroda za głowę.** Gdy postrzegana moralność regionu spadnie do
  −60 lub niżej, region wystawia nagrodę: łowcy nagród polują na gracza,
  strażnicy go zatrzymują. Czyny odkupienia i czas bez nowych świadków
  podnoszą reputację z powrotem.
- **Rdzeń NEON-a** prowadzi ten sam model po stronie serwera
  (`GET /reputation?player=`, `POST /witness`): zwraca prawdę NEON-a,
  postrzeganą moralność per region, pewność, aktywne nagrody i listę
  regionów, w których reputacja rozjeżdża się z prawdą.

## Przykłady

1. **Czysty gracz, empatyczny medyk.** Gracz uratował ocalałego na oczach
   medyka. Medyk: zaufanie 0,8 → reakcja pomocy: leczy za darmo,
   oferuje schronienie i zadanie zaufania „Zaufanie ocalałych".
2. **Neutralny gracz, strachliwy ocalały.** Brak pamięci czynów: ocena
   0, pewność niska → ostrożna uprzejmość, rozmowa z dystansu, standardowe
   ceny u handlarza obok.
3. **Winny gracz, odważny strażnik.** Strażnik widział kradzież i krzywdę:
   ocena −55, pewność 0,7 → konfrontacja, alarm, próba zatrzymania;
   przy oporze — obrona i walka.
4. **Winny gracz, chciwy handlarz.** Handlarz słyszał plotkę (ocena −40):
   zamiast odmawiać, handluje z mnożnikiem ×1,6 — „Dla ciebie specjalna
   cena. Bardzo specjalna."
5. **Winny bez świadków.** Gracz okradł pusty magazyn nocą. NEON zapisał
   czyn (prawda: −6), ale żaden NPC go nie widział: reputacja bez zmian,
   handlarz wita go jak czystego. Dopiero kolejny czyn przy świadkach
   uruchamia plotkę — i region zaczyna go unikać.
6. **Winny, empatyczny starszy.** Ocena −45, ale empatia starszego 0,8:
   zamiast alarmu oferuje zadanie odkupienia „Zwrot długu" — zwróć
   żywność i pomóż ocalałym, a obóz znów ci zaufa.

## Pliki

- UE5: `Source/LastNeon/NPC/` — `NPCTypes.h`,
  `NPCPsychologyComponent`, `NPCCharacter`, `NPCAIController`,
  `ReputationSubsystem`; integracje w `FateComponent` (czyn → świadkowie),
  `MarketComponent` (ceny z oceny NPC), `QuestComponent` (zadania
  zaufania i odkupienia NPC), `LastNeonSaveGame` (pamięć NPC).
- Rdzeń NEON-a: `neon-core-server/reputation.py` + endpointy
  `POST /witness`, `GET /reputation` w `neon_core_server.py`.

## Ograniczenia

- Brak kompilacji UE5 w tym środowisku (kod zweryfikowany statycznie,
  jak poprzednie etapy); animacje gestów i dialogi głosowe to Blueprinty
  w edytorze — C++ wystawia delegaty i stany.
- Skala czasu plotki w becie (2 min/skok) jest przyspieszona do testów;
  docelowo propagacja w godzinach czasu świata.
- Reputacja serwera jest per nazwa gracza (produkcja: backend kont
  z etapu multiplayer).
