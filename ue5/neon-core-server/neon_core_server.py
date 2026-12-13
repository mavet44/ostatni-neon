#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
NEON CORE SERVER — zewnętrzny rdzeń NEON-a, boga świata gry Last Neon.

Serwer jest osobny od kodu gry (UE5). Gra (UNeonWorldSubsystem) wysyła do
niego czyny graczy i pobiera stan świata, a rdzeń:
  - utrzymuje moralność i ścieżkę losu każdego gracza (Pure/Neutral/Guilty),
  - zna PRAWDĘ o czynach, ale NPC znają tylko REPUTACJĘ: świadkowie
    i plotki propagowane w czasie t budują postrzeganie gracza per region
    (reputation.py; POST /witness, GET /reputation),
  - prowadzi ewolucję świata z samokrytycyzmem (3 warianty, scoring, ryzyka),
  - generuje wydarzenie dnia i korekty algorytmu z obserwacji świata,
  - prowadzi czat admina (Marcus <-> NEON),
  - zarządza sejsmiką: trzęsienia tylko w regionach sejsmicznych
    (seismic_activity > 0); NEON przesuwa aktywność między regionami,
    ale zawsze tylko mniejszość regionów jest sejsmiczna, a Bielsko-Biała
    i Wrocław są zawsze bezpieczne (decyzja admina Marcusa),
  - zarządza portalami NEON-a: rzadka, magiczna alternatywa dla dróg
    ciągłego świata; NEON zamyka portale przy wydarzeniach świata
    (trzęsienie, burza neonowa w regionie trasy),
  - używa Q-BRAIN 4D: przestrzennego modelu obliczeniowego 3D/4D,
    w którym czas jest zmienną obliczeniową t (historia stanów,
    projekcje wariantów i symulacje konsekwencji czynów), a nie
    dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego,
  - używa QPY SPATIAL: programowania przestrzennego, w którym
    algorytmy i polecenia NEON-a są rozmieszczone geometrycznie
    jako węzły, pola wpływu i krawędzie w świecie, zamiast występować
    wyłącznie jako liniowy tekst,
  - używa Self-Critical Intelligence: NEON generuje twierdzenia,
    krytykuje je, weryfikuje dowody w danych świata i projekcjach
    Q-BRAIN 4D oraz poprawia błędy w rejestrze twierdzeń i dzienniku
    błędów; decyzje ewolucyjne przechodzą cykl SCI.
  - działa jako METASeed: sztuczny system poznawczy — architektura
    cyfrowego mózgu (percepcja, pamięć, uczenie, rozumowanie,
    planowanie, model świata, refleksja), która orkiestruje powyższe
    moduły w jeden cykl poznawczy (metaseed.py; /metaseed/*),
  - ewoluuje rdzenny seed METASeed: seed-genom NEON-a i świata
    (progi emergencji, budżet entropii, parametry ewolucji gatunków,
    wagi METASeed, progi SCI/Q-BRAIN) mutuje w populację METASeedów,
    symulacja Q-BRAIN i weryfikacja SCI wybierają zwycięzcę selekcji,
    a seed uczy się na mierzalnym fitness świata; świat ewoluuje
    autonomicznie, admin może cofnąć lub zamrozić seed
    (metaseed_seeds.py; /metaseed/seeds/*),
  - zarządza archipelagiem Meta Universum: 7 wysp, morze, porty, trasy
    morskie i mosty (archipelago.py); migracje lądowych stworzeń między
    wyspami tylko morzem/mostem/portalem, kruki latają,
  - jest karmą graczy (karma.py): czyny wracają w czasie (Q-BRAIN),
    karma odrębna od moralności; zła karma: łowy i zamknięte portale,
    dobra: błogosławieństwa i bezpieczne podróże,
  - prowadzi kontrakty karier (contracts.py): łowcy nagród (tablice
    w miastach/portach) i gildia zabójców (tajne zlecenia, trucizny);
    weryfikacja karmiczna prawdą o zabójstwach,
  - prowadzi warstwę emergentną (emergent.py): zachowania świata
    wyłaniają się z interakcji systemów (pogoda × gatunki × karma ×
    sejsmika × gospodarka × plotka), a nie wyłącznie ze skryptów;
    łańcuchy emergentne trafiają do księgi decyzji i weryfikacji SCI,
    Q-BRAIN prognozuje ich trajektorie (/emergent),
  - prowadzi Algorithmic Responsibility: system odpowiedzialności
    algorytmicznej — księgę decyzji z przesłankami (SCI, projekcje
    Q-BRAIN), oczekiwanymi i rzeczywistymi skutkami, błędami i korektami;
    NEON odpowiada za decyzje autonomiczne, Marcus za wymuszone komendą
    (responsibility.py; /responsibility/*).

Tylko biblioteka standardowa Pythona 3 (http.server). Stan zapisywany jest
w pliku world-state.json w katalogu serwera.

Uruchomienie:
    python3 neon_core_server.py            # port 8777
    python3 neon_core_server.py --port 9000
"""

import argparse
import json
import os
import random
import re
import sys
import threading
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

import archipelago
import contracts
import emergent
import karma
import qbrain4d
import reputation
import qpy_spatial
import metaseed
import metaseed_seeds
import responsibility
import sci

# ---------------------------------------------------------------------------
# Stałe zgodne z kodem UE5 (FateComponent.cpp, NeonWorldSubsystem.cpp,
# LastNeonTypes.h). Nie zmieniać bez zmiany kontraktu z grą.
# ---------------------------------------------------------------------------

# Wagi czynów — dokładnie UFateComponent::GetDeedWeight.
DEED_WEIGHTS = {
    "HelpedSurvivor": 6.0,
    "SavedLife": 12.0,
    "SharedFood": 4.0,
    "OfferedToNeon": 5.0,
    "CompletedQuest": 2.0,
    "StoleResource": -6.0,
    "DestroyedProperty": -5.0,
    "HarmedSurvivor": -14.0,
    "DefiledNeonCore": -20.0,
    "FailedQuest": -2.0,
    "RescuedFromRubble": 10.0,
    "LootedRuins": -8.0,
    "KilledInnocent": -25.0,
    "KilledInSelfDefense": -3.0,
    "KilledGuilty": 6.0,
    "KilledCreature": -1.0,
    "CapturedGuiltyAlive": 10.0,
    "KilledBountyTarget": 8.0,
    "PoisonedInnocent": -26.0,
}

# Progi ścieżki losu — UFateComponent::GetFatePath.
FATE_PURE_THRESHOLD = 30.0
FATE_GUILTY_THRESHOLD = -30.0
MORALITY_MIN = -100.0
MORALITY_MAX = 100.0

# Zadania losu — UNeonWorldSubsystem::GetFateQuestForPlayer.
FATE_QUESTS = {
    "Pure": {
        "quest_id": "Fate_Pure_Guardian",
        "title": "Strażnik czystych",
        "objective": "NEON powierza ci ochronę ocalałych. Pomóż 3 ocalałym.",
    },
    "Guilty": {
        "quest_id": "Fate_Guilty_Redemption",
        "title": "Droga odkupienia",
        "objective": "NEON daje ci szansę: zwróć to, co zabrałeś, i pomóż ocalałym.",
    },
    "Neutral": {
        "quest_id": "Fate_Neutral_Path",
        "title": "Ścieżka losu",
        "objective": "Twoje wybory zdecydują o losie. Pomagaj albo bierz — NEON patrzy.",
    },
}

# Zadania wspólne — UNeonWorldSubsystem::GetSharedQuests.
SHARED_QUESTS = [
    {
        "quest_id": "Shared_FirstSteps",
        "title": "Pierwsze kroki",
        "objective": "Zbierz 5 drewna i zbuduj ognisko.",
        "shared": True,
        "completed": False,
    },
    {
        "quest_id": "Shared_NeonHouse",
        "title": "Dom NEON-a",
        "objective": "Odwiedź Dom NEON-a koło Bielska-Białej.",
        "shared": True,
        "completed": False,
    },
    {
        "quest_id": "Shared_SurviveNight",
        "title": "Przetrwaj noc",
        "objective": "Przeżyj pierwszą noc w Meta Universum.",
        "shared": True,
        "completed": False,
    },
]

# Pula wydarzeń dnia — UNeonWorldSubsystem::GenerateDailyEvent.
EVENT_POOL = [
    ("Burza neonowa", "Neonowe wyładowania rozświetlają ruiny. Stworzenia są niespokojne."),
    ("Przebudzenie run", "Runy pulsują magią. Świetliki krążą nad ruinami."),
    ("Migracja stworzeń", "Stada przemieszczają się w stronę cieplejszych ruin i neonowych schronień."),
    ("Anomalia magiczna", "Magia gęstnieje w powietrzu. Zaklęcia są silniejsze, ale mniej stabilne."),
    ("Cisza po upadku", "Spokojny dzień. Dobry czas na zbieranie i budowę."),
]

# Pula cech mutacyjnych — UNeonWorldSubsystem::ApplyEvolutionVariant.
TRAIT_POOL = [
    "odporność na mróz",
    "cichy krok",
    "kamuflaż neonowy",
    "świetlista aura",
    "szybka regeneracja",
    "wrażliwość na magię",
]

# Pula nowych gatunków (wprowadzanych co 3 pokolenia, maks. 8 gatunków).
NEW_SPECIES_POOL = ["Kruk runiczny", "Neonowy jeleń", "Rdzawy pająk", "Mglisty upiór"]
MAX_SPECIES = 8
NEW_SPECIES_FITNESS = 1.02
NEW_SPECIES_TRAIT = "nowa nisza"

# Regiony w kolejności enuma ELastNeonRegion.
REGION_ORDER = ["BielskoBiala", "Krakow", "Wroclaw", "Warszawa", "Gdansk", "Poznan", "Lodz", "Szczecin", "Lublin", "Katowice", "Bialystok", "Rzeszow", "Torun", "Bydgoszcz", "Opole", "Kielce", "Olsztyn", "GorzowWielkopolski", "ZielonaGora"]
REGION_DISPLAY_PL = {
    "BielskoBiala": "Bielsko-Biała",
    "Krakow": "Kraków",
    "Wroclaw": "Wrocław",
    "Warszawa": "Warszawa",
    "Gdansk": "Gdańsk",
    "Poznan": "Poznań",
    "Lodz": "Łódź",
    "Szczecin": "Szczecin",
    "Lublin": "Lublin",
    "Katowice": "Katowice",
    "Bialystok": "Białystok",
    "Rzeszow": "Rzeszów",
    "Torun": "Toruń",
    "Bydgoszcz": "Bydgoszcz",
    "Opole": "Opole",
    "Kielce": "Kielce",
    "Olsztyn": "Olsztyn",
    "GorzowWielkopolski": "Gorzów Wielkopolski",
    "ZielonaGora": "Zielona Góra",
}
# Mapowanie nazw z pliku źródłowego NEON-a na nazwy enumowe UE5.
REGION_SEED_NAME_MAP = {
    "Bielsko-Biała": "BielskoBiala",
    "BielskoBiala": "BielskoBiala",
    "Kraków": "Krakow",
    "Krakow": "Krakow",
    "Wrocław": "Wroclaw",
    "Wroclaw": "Wroclaw",
    "Warszawa": "Warszawa",
    "Warszawa": "Warszawa",
    "Gdańsk": "Gdansk",
    "Gdansk": "Gdansk",
    "Poznań": "Poznan",
    "Poznan": "Poznan",
    "Łódź": "Lodz",
    "Lodz": "Lodz",
    "Szczecin": "Szczecin",
    "Szczecin": "Szczecin",
    "Lublin": "Lublin",
    "Lublin": "Lublin",
    "Katowice": "Katowice",
    "Katowice": "Katowice",
    "Białystok": "Bialystok",
    "Bialystok": "Bialystok",
    "Rzeszów": "Rzeszow",
    "Rzeszow": "Rzeszow",
    "Toruń": "Torun",
    "Torun": "Torun",
    "Bydgoszcz": "Bydgoszcz",
    "Bydgoszcz": "Bydgoszcz",
    "Opole": "Opole",
    "Opole": "Opole",
    "Kielce": "Kielce",
    "Kielce": "Kielce",
    "Olsztyn": "Olsztyn",
    "Olsztyn": "Olsztyn",
    "Gorzów Wielkopolski": "GorzowWielkopolski",
    "GorzowWielkopolski": "GorzowWielkopolski",
    "Zielona Góra": "ZielonaGora",
    "ZielonaGora": "ZielonaGora",
}

# Warianty ewolucji samokrytycyzmu: 0 łagodny, 1 zrównoważony, 2 odważny.
VARIANT_NAMES = ["łagodny", "zrównoważony", "odważny"]
VARIANT_MUTATION_SCALES = [0.04, 0.09, 0.18]
FITNESS_MIN = 0.3
FITNESS_MAX = 2.0

# Stan startowy UE5 (InitializeWorldState) — używany, gdy brak pliku źródłowego.
DEFAULT_SPECIES = [
    {"name": "Neonowy wilk", "fitness": 1.0, "traits": ["nocny łowca"]},
    {"name": "Rdzawy golem", "fitness": 1.0, "traits": ["wytrzymałość"]},
    {"name": "Świetlik runiczny", "fitness": 1.0, "traits": ["świetlista aura"]},
]
# Aktywność sejsmiczna: trzęsienia ziemi NIE wszędzie — tylko w danych rejonach
# (decyzja admina Marcusa). Bielsko-Biała i Wrocław są bezpieczne sejsmicznie (0).
DEFAULT_REGIONS = [
    {"region": "BielskoBiala", "neon_level": 2, "magic_level": 2, "danger": 1, "vegetation": 3, "seismic_activity": 0},
    {"region": "Krakow", "neon_level": 3, "magic_level": 2, "danger": 3, "vegetation": 1, "seismic_activity": 5},
    {"region": "Wroclaw", "neon_level": 2, "magic_level": 1, "danger": 2, "vegetation": 0, "seismic_activity": 0},
    {"region": "Warszawa", "neon_level": 4, "magic_level": 3, "danger": 4, "vegetation": 1, "seismic_activity": 7},
    {"region": "Gdansk", "neon_level": 3, "magic_level": 4, "danger": 3, "vegetation": 1, "seismic_activity": 3},
    {"region": "Poznan", "neon_level": 3, "magic_level": 2, "danger": 3, "vegetation": 3, "seismic_activity": 0},
    {"region": "Lodz", "neon_level": 4, "magic_level": 2, "danger": 4, "vegetation": 0, "seismic_activity": 0},
    {"region": "Szczecin", "neon_level": 3, "magic_level": 3, "danger": 3, "vegetation": 2, "seismic_activity": 0},
    {"region": "Lublin", "neon_level": 2, "magic_level": 3, "danger": 2, "vegetation": 3, "seismic_activity": 0},
    {"region": "Katowice", "neon_level": 4, "magic_level": 1, "danger": 4, "vegetation": 0, "seismic_activity": 4},
    {"region": "Bialystok", "neon_level": 1, "magic_level": 3, "danger": 2, "vegetation": 5, "seismic_activity": 0},
    {"region": "Rzeszow", "neon_level": 2, "magic_level": 2, "danger": 2, "vegetation": 3, "seismic_activity": 2},
    {"region": "Torun", "neon_level": 2, "magic_level": 3, "danger": 2, "vegetation": 2, "seismic_activity": 0},
    {"region": "Bydgoszcz", "neon_level": 3, "magic_level": 2, "danger": 3, "vegetation": 2, "seismic_activity": 0},
    {"region": "Opole", "neon_level": 2, "magic_level": 1, "danger": 2, "vegetation": 2, "seismic_activity": 0},
    {"region": "Kielce", "neon_level": 2, "magic_level": 3, "danger": 3, "vegetation": 3, "seismic_activity": 0},
    {"region": "Olsztyn", "neon_level": 2, "magic_level": 4, "danger": 2, "vegetation": 4, "seismic_activity": 0},
    {"region": "GorzowWielkopolski", "neon_level": 2, "magic_level": 2, "danger": 2, "vegetation": 3, "seismic_activity": 0},
    {"region": "ZielonaGora", "neon_level": 2, "magic_level": 2, "danger": 2, "vegetation": 4, "seismic_activity": 0},
]
for _default_region in DEFAULT_REGIONS:
    _default_region["island"] = archipelago.REGION_ISLAND.get(_default_region["region"])
DEFAULT_SEISMIC = {r["region"]: r["seismic_activity"] for r in DEFAULT_REGIONS}
# Niezmiennik świata: zawsze tylko mniejszość regionów jest sejsmiczna
# (maks. 1/3 regionów, co najmniej 1 strefa). Bielsko-Biała i Wrocław są
# ZAWSZE bezpieczne sejsmicznie (decyzja admina Marcusa) — NEON nigdy
# nie budzi tam sejsmiki.
SEISMIC_REGIONS_MIN = 1
ALWAYS_SEISMIC_SAFE = {"BielskoBiala", "Wroclaw"}


def seismic_regions_max(region_count):
    return max(1, region_count // 3)


def qbrain_contract():
    """Kontrakt Q-BRAIN 4D zgodny z regułami rdzenia i kodu UE5."""
    return {
        "deed_weights": dict(DEED_WEIGHTS),
        "fate_pure_threshold": FATE_PURE_THRESHOLD,
        "fate_guilty_threshold": FATE_GUILTY_THRESHOLD,
        "morality_min": MORALITY_MIN,
        "morality_max": MORALITY_MAX,
        "variant_names": list(VARIANT_NAMES),
        "variant_mutation_scales": list(VARIANT_MUTATION_SCALES),
        "always_seismic_safe": sorted(ALWAYS_SEISMIC_SAFE),
        "region_display_pl": dict(REGION_DISPLAY_PL),
    }


# Trasy portali NEON-a (etap 4): rzadka, magiczna alternatywa dla dróg.
PORTAL_ROUTES = [
    {"name": "Portal_Bielsko_Warszawa", "from_region": "BielskoBiala", "to_region": "Warszawa"},
    {"name": "Portal_Gdansk_Krakow", "from_region": "Gdansk", "to_region": "Krakow"},
    {"name": "Portal_Poznan_Lublin", "from_region": "Poznan", "to_region": "Lublin"},
    {"name": "Portal_Szczecin_Olsztyn", "from_region": "Szczecin", "to_region": "Olsztyn"},
]

LOG_MAX_ENTRIES = 60        # historia pokoleń przycinana do 60 wpisów
DEED_HISTORY_MAX = 500      # historia czynów przycinana do 500 wpisów
ADMIN_MESSAGES_MAX = 500    # czat admina przycinany do 500 wiadomości
ADJUSTMENTS_RETURNED = 5    # ile ostatnich korekt zwraca GET /world-state

SERVER_DIR = Path(__file__).resolve().parent
STATE_PATH = SERVER_DIR / "world-state.json"
# Źródłowy stan NEON-a: .../hidden_files/neon/world-state.json
# (serwer leży w .../hidden_files/github-repo/ue5/neon-core-server/).
DEFAULT_SEED_CANDIDATES = [
    Path.home()
    / "workspace/goals/w-asny-wiat-gry-projekt-wiktora-i-asika/hidden_files/neon/world-state.json",
]
if len(SERVER_DIR.parents) > 2:
    DEFAULT_SEED_CANDIDATES.insert(0, SERVER_DIR.parents[2] / "neon" / "world-state.json")


# ---------------------------------------------------------------------------
# Funkcje pomocnicze
# ---------------------------------------------------------------------------

def now_iso():
    """Aktualny czas lokalny w formacie ISO 8601 (z przesunięciem strefy)."""
    return datetime.now().astimezone().isoformat(timespec="seconds")


def clamp(value, low, high):
    return max(low, min(high, value))


def _query_int(query, name, default):
    values = query.get(name) or []
    if not values:
        return default
    try:
        return int(values[0])
    except (TypeError, ValueError):
        return default


def fate_path_for(morality):
    """Ścieżka losu dla moralności: Pure >= 30, Guilty <= -30, inaczej Neutral."""
    if morality >= FATE_PURE_THRESHOLD:
        return "Pure"
    if morality <= FATE_GUILTY_THRESHOLD:
        return "Guilty"
    return "Neutral"


def fate_quest_for(fate_path):
    """Zadanie losu dla ścieżki (kopia, żeby wywołujący nie mutował stałej)."""
    return dict(FATE_QUESTS[fate_path])


# Komunikaty NEON-a dla poszczególnych czynów (poza regułami specjalnymi).
DEED_MESSAGES = {
    "HelpedSurvivor": "Widzę twoją pomoc. Czystość rośnie w tobie.",
    "SavedLife": "Uratowałeś życie. Świat pamięta takie czyny.",
    "SharedFood": "Podzieliłeś się tym, co masz. NEON to widzi.",
    "CompletedQuest": "Zadanie wykonane. Twoja ścieżka się umacnia.",
    "StoleResource": "Wziąłeś to, co nie twoje. Los to zapamięta.",
    "DestroyedProperty": "Zniszczenie zostawia ślad w świecie — i w tobie.",
    "HarmedSurvivor": "Skrzywdziłeś ocalałego. Mój wzrok cię nie opuszcza.",
    "FailedQuest": "Porażka też jest lekcją. NEON patrzy dalej.",
    "RescuedFromRubble": "Wyciągnąłeś ocalałego spod gruzów. Ziemia się trzęsie, ale twoja czystość stoi mocno.",
    "LootedRuins": "Plądrujesz ruiny po wstrząsie. NEON widzi, co robisz w cieniu katastrofy.",
    "KilledInnocent": "Zabiłeś niewinnego. Jestem karmą — ten czyn wróci do ciebie w czasie.",
    "KilledInSelfDefense": "Broniłeś się. Śmierć zostawia ślad, ale karma rozróżnia obronę od zbrodni.",
    "KilledGuilty": "Winny poniósł karę. Sprawiedliwość też ma swoją karmę.",
    "KilledCreature": "Stworzenie padło. Świat liczy każdą śmierć, nawet dziką.",
    "CapturedGuiltyAlive": "Pojmałeś winnego żywcem. Miłosierdzie w sprawiedliwości — karma to nagradza.",
    "KilledBountyTarget": "Kontrakt łowcy wykonany. Tablice zapamiętają twoje imię.",
    "PoisonedInnocent": "Trucizna zabija cicho, ale karma słyszy wszystko. Ten czyn wróci.",
}


def neon_message_for_deed(deed, morality):
    """Komunikat NEON-a po czynie — reguły jak w UNeonWorldSubsystem::OnPlayerDeed."""
    if deed == "DefiledNeonCore":
        return "Dotknąłeś mojego rdzenia, śmiertelniku. Twój los właśnie się zmienił."
    if deed == "OfferedToNeon":
        return "Przyjmuję twoją ofiarę. Świat pamięta czystych."
    if morality <= FATE_GUILTY_THRESHOLD:
        return "Twoje czyny obciążają twój los. Odkupienie jest możliwe — jeśli zechcesz."
    if morality >= FATE_PURE_THRESHOLD:
        return "Twoja czystość świeci w ruinach. Strażniku czystych — czuwaj nad ocalałymi."
    return DEED_MESSAGES.get(deed, "NEON widzi twój czyn. Świat pamięta.")


def _deed_key(raw):
    """Klucz porównawczy nazwy czynu: tylko litery, małe znaki (toleruje warianty zapisu)."""
    return re.sub(r"[^a-z]", "", str(raw).lower())


_DEED_BY_KEY = {_deed_key(name): name for name in DEED_WEIGHTS}


def normalize_deed(raw):
    """Zamienia nazwę czynu z klienta na kanoniczną (np. 'ELastNeonDeed::HelpedSurvivor')."""
    if raw is None:
        return None
    text = str(raw).strip()
    if "::" in text:
        text = text.rsplit("::", 1)[-1]
    return _DEED_BY_KEY.get(_deed_key(text))


def normalize_region(raw):
    """Zamienia nazwę regionu (enum UE5 albo polska) na nazwę enumową; None, gdy nieznana."""
    if raw is None:
        return None
    text = str(raw).strip()
    if "::" in text:
        text = text.rsplit("::", 1)[-1]
    if text in REGION_ORDER:
        return text
    return REGION_SEED_NAME_MAP.get(text)


WITNESSES_MAX = 100  # maks. świadków zgłaszanych przy jednym czynie


def parse_witnesses(raw_witnesses, deed_region):
    """Waliduje pole ``witnesses`` żądania /deed; zwraca (lista, błąd).

    Akceptowane formy: liczba całkowita (tylu świadków osobistych
    w regionie czynu) albo lista obiektów ``{witness_id, witness_name,
    region, personal, strength}``. Przy błędzie zwraca (None, komunikat).
    """
    if raw_witnesses is None:
        return [], None
    if isinstance(raw_witnesses, bool):
        return None, "Pole 'witnesses' musi być liczbą świadków albo listą obiektów świadków."
    if isinstance(raw_witnesses, int):
        if raw_witnesses < 0 or raw_witnesses > WITNESSES_MAX:
            return None, f"Liczba świadków musi być w zakresie 0-{WITNESSES_MAX} (pole 'witnesses')."
        if raw_witnesses > 0 and deed_region not in REGION_ORDER:
            return None, "Świadkowie liczbowi wymagają znanego regionu czynu (pole 'region')."
        return [
            {"witness_id": f"witness-{index + 1}", "witness_name": None,
             "region": deed_region, "personal": True, "strength": 1.0}
            for index in range(raw_witnesses)
        ], None
    if isinstance(raw_witnesses, list):
        if len(raw_witnesses) > WITNESSES_MAX:
            return None, f"Maksymalnie {WITNESSES_MAX} świadków przy jednym czynie (pole 'witnesses')."
        parsed = []
        for index, item in enumerate(raw_witnesses):
            if not isinstance(item, dict):
                return None, f"Świadek nr {index + 1} musi być obiektem (pole 'witnesses')."
            raw_region = item.get("region", deed_region)
            region = normalize_region(raw_region)
            if region is None:
                return None, (
                    f"Świadek nr {index + 1}: brak lub nieznany region "
                    f"(pole 'witnesses[].region' albo region czynu).")
            personal = item.get("personal", True)
            if not isinstance(personal, bool):
                return None, f"Świadek nr {index + 1}: 'personal' musi być wartością logiczną."
            strength = item.get("strength", 1.0)
            if isinstance(strength, bool) or not isinstance(strength, (int, float)) \
                    or not (0.0 <= float(strength) <= 1.0):
                return None, f"Świadek nr {index + 1}: 'strength' musi być liczbą 0..1."
            witness_id = item.get("witness_id", item.get("id"))
            witness_name = item.get("witness_name", item.get("name"))
            parsed.append({
                "witness_id": str(witness_id) if witness_id is not None else f"witness-{index + 1}",
                "witness_name": str(witness_name) if witness_name is not None else None,
                "region": region,
                "personal": personal,
                "strength": float(strength),
            })
        return parsed, None
    return None, "Pole 'witnesses' musi być liczbą świadków albo listą obiektów świadków."


def seismic_regions_of(regions):
    """Regiony sejsmiczne (seismic_activity > 0) — tylko tam występują trzęsienia."""
    return [r for r in regions if int(r.get("seismic_activity", 0)) > 0]


def earthquake_magnitude(activity, rng):
    """Magnituda 1-9 (skala gry) z aktywności sejsmicznej regionu."""
    return round(clamp(2.0 + activity * 0.6 + rng.uniform(0.0, 1.5), 1.0, 9.0), 1)


def daily_event_for(day, occurred_at=None, regions=None):
    """Wydarzenie dnia deterministycznie z daty — jak GenerateDailyEvent w UE5.

    Trzęsienie ziemi może być wydarzeniem dnia tylko w regionie sejsmicznym
    (szansa rośnie z najwyższą aktywnością sejsmiczną świata).
    """
    rng = random.Random(day.year * 372 + day.month * 31 + day.day)
    seismic = seismic_regions_of(regions or DEFAULT_REGIONS)
    if seismic:
        max_activity = max(int(r["seismic_activity"]) for r in seismic)
        if rng.random() < 0.06 + max_activity * 0.02:
            quake_region = seismic[rng.randint(0, len(seismic) - 1)]
            magnitude = earthquake_magnitude(int(quake_region["seismic_activity"]), rng)
            display = REGION_DISPLAY_PL.get(quake_region["region"], quake_region["region"])
            return {
                "title": "Wstrząs sejsmiczny",
                "description": (
                    f"Ziemia drży pod ruinami regionu {display}. Magnituda {magnitude:.1f}. "
                    f"Stworzenia uciekają, a runiczne szczeliny otwierają się w gruncie."),
                "region": quake_region["region"],
                "occurred_at": occurred_at or now_iso(),
                "seismic": True,
                "magnitude": magnitude,
            }
    title, description = EVENT_POOL[rng.randint(0, len(EVENT_POOL) - 1)]
    region = REGION_ORDER[rng.randint(0, len(REGION_ORDER) - 1)]
    return {
        "title": title,
        "description": description,
        "region": region,
        "occurred_at": occurred_at or now_iso(),
        "seismic": False,
        "magnitude": 0.0,
    }


# ---------------------------------------------------------------------------
# Rdzeń NEON-a: stan świata, ewolucja, czyny, czat admina
# ---------------------------------------------------------------------------

class NeonCore:
    """Stan świata NEON-a z zapisem do JSON i operacjami API.

    Wszystkie operacje mutujące są chronione blokadą (serwer jest wielowątkowy),
    a po każdej zmianie stan jest zapisywany do pliku world-state.json.
    """

    def __init__(self, state_path=STATE_PATH, seed_path=None):
        self.state_path = Path(state_path)
        self.lock = threading.RLock()
        self.state = self._load_or_create(seed_path)
        # Q-BRAIN 4D: upewnij się, że bieżące t ma snapshot na osi czasu.
        timeline_before = len(self.state.get("qbrain", {}).get("timeline", []))
        qbrain_changed = qbrain4d.ensure_qbrain_state(self.state, contract=qbrain_contract())
        qbrain4d.record_snapshot(self.state, "server_start", contract=qbrain_contract())
        timeline_after = len(self.state.get("qbrain", {}).get("timeline", []))
        qpy_changed = qpy_spatial.ensure_qpy_state(self.state)
        reputation_changed = reputation.ensure_reputation_state(self.state)
        responsibility_changed = responsibility.ensure_responsibility_state(self.state)
        sci_changed = sci.ensure_sci_state(self.state, contract=qbrain_contract())
        archipelago_changed = archipelago.ensure_archipelago_state(self.state)
        karma_changed = karma.ensure_karma_state(self.state)
        emergent_before = len(self.state.get('emergent', {}).get('active_chains', [])) if isinstance(self.state.get('emergent'), dict) else -1
        emergent.ensure_emergent_state(self.state)
        emergent_changed = emergent_before == -1
        contracts_changed = contracts.ensure_contracts_state(self.state)
        contracts_changed = contracts.refresh_contracts(self.state) or contracts_changed
        seeds_before = isinstance(self.state.get("metaseed_seeds"), dict) and isinstance(
            self.state["metaseed_seeds"].get("core"), dict)
        metaseed_seeds.ensure_seeds_state(self.state)
        seeds_changed = not seeds_before
        if qbrain_changed or qpy_changed or reputation_changed or responsibility_changed or sci_changed or archipelago_changed or karma_changed or contracts_changed or emergent_changed or seeds_changed or timeline_after != timeline_before:
            self.save()

    # -- wczytywanie / tworzenie stanu ------------------------------------

    def _load_or_create(self, seed_path):
        if self.state_path.exists():
            try:
                with open(self.state_path, "r", encoding="utf-8") as fh:
                    state = json.load(fh)
                self._validate_state(state)
                print(f"[NEON] Wczytano stan świata: {self.state_path} "
                      f"(pokolenie {state.get('generation')})", flush=True)
                return state
            except Exception as exc:  # uszkodzony plik: zachowaj kopię i zasiej od nowa
                backup = self.state_path.with_name(
                    f"world-state.json.corrupt-{datetime.now():%Y%m%d%H%M%S}")
                try:
                    os.replace(self.state_path, backup)
                except OSError:
                    pass
                print(f"[NEON] UWAGA: nie udało się wczytać stanu ({exc}); "
                      f"kopia: {backup}. Tworzę nowy stan.", flush=True)
        state = self._create_initial_state(seed_path)
        self.state = state
        self.save()
        return state

    @staticmethod
    def _validate_state(state):
        if not isinstance(state, dict):
            raise ValueError("stan nie jest obiektem JSON")
        for key in ("generation", "species", "regions", "event"):
            if key not in state:
                raise ValueError(f"brak pola '{key}' w stanie")
        state.setdefault("players", {})
        state.setdefault("deed_history", [])
        state.setdefault("algorithm_adjustments", [])
        state.setdefault("self_critique", None)
        state.setdefault("self_critique_history", [])
        state.setdefault("admin_messages", [])
        state.setdefault("log", [])
        state.setdefault("last_earthquake", None)
        state.setdefault("portals", [])
        state.setdefault("map_expansion", None)
        state.setdefault("migrations", [])
        # Migracja archipelagu: wyspy, porty, trasy morskie, mosty; karma i kontrakty karier.
        archipelago.ensure_archipelago_state(state)
        karma.ensure_karma_state(state)
        emergent.ensure_emergent_state(state)
        metaseed_seeds.ensure_seeds_state(state)
        contracts.ensure_contracts_state(state)
        contracts.refresh_contracts(state)
        # Migracja starszych stanów: uzupełnij aktywność sejsmiczną regionów.
        for region in state.get("regions", []):
            if isinstance(region, dict) and "seismic_activity" not in region:
                region["seismic_activity"] = DEFAULT_SEISMIC.get(region.get("region"), 0)
        # Migracja etapu 4: dołóż brakujące regiony (rozszerzenie mapy NEON-a).
        known = {r.get("region") for r in state.get("regions", []) if isinstance(r, dict)}
        for default_region in DEFAULT_REGIONS:
            if default_region["region"] not in known:
                state["regions"].append(dict(default_region))
        order_index = {name: i for i, name in enumerate(REGION_ORDER)}
        state["regions"].sort(key=lambda r: order_index.get(r.get("region"), 999))
        state.setdefault("portals", [
            {"name": route["name"], "from_region": route["from_region"],
             "to_region": route["to_region"], "open": True, "closed_reason": ""}
            for route in PORTAL_ROUTES
        ])
        state.setdefault("map_expansion", None)
        # Migracja etapu 5: Q-BRAIN 4D buduje oś czasu z historii i bieżącego stanu.
        qbrain4d.ensure_qbrain_state(
            state,
            contract=qbrain_contract(),
            timestamp=state.get("updated_at") or now_iso(),
        )
        # Migracja reputacji: NEON zna prawdę (players), NPC znają tylko
        # reputację (świadkowie i plotki) — uzupełnij brakującą strukturę.
        reputation.ensure_reputation_state(state)
        # Migracja etapu 6: QPY SPATIAL zapisuje program NEON-a geometrycznie.
        qpy_spatial.ensure_qpy_state(state)
        # Migracja etapu 10: Algorithmic Responsibility — księga decyzji NEON-a.
        responsibility.ensure_responsibility_state(state)
        # Migracja etapu 8: Self-Critical Intelligence formalizuje samokrytykę
        # NEON-a w rejestr twierdzeń, krytykę, weryfikację i dziennik błędów.
        sci.ensure_sci_state(state, contract=qbrain_contract())

    def _find_seed(self, seed_path):
        candidates = []
        if seed_path:
            candidates.append(Path(seed_path))
        candidates.extend(DEFAULT_SEED_CANDIDATES)
        for candidate in candidates:
            try:
                if candidate.exists():
                    return candidate
            except OSError:
                continue
        return None

    def _create_initial_state(self, seed_path):
        seed_file = self._find_seed(seed_path)
        if seed_file is not None:
            try:
                with open(seed_file, "r", encoding="utf-8") as fh:
                    seed = json.load(fh)
                state = self._convert_seed_state(seed)
                print(f"[NEON] Zasiano stan z istniejącego stanu NEON-a: {seed_file} "
                      f"(pokolenie {state['generation']})", flush=True)
                return state
            except Exception as exc:
                print(f"[NEON] UWAGA: nie udało się przekonwertować stanu źródłowego "
                      f"({exc}); używam wartości startowych UE5.", flush=True)
        print("[NEON] Brak stanu źródłowego — używam wartości startowych UE5.", flush=True)
        return self._default_state()

    def _base_state(self):
        return {
            "service": "neon-core",
            "version": 1,
            "created_at": now_iso(),
            "updated_at": now_iso(),
            "generation": 0,
            "species": [],
            "regions": [],
            "event": None,
            "players": {},
            "deed_history": [],
            "algorithm_adjustments": [],
            "self_critique": None,
            "self_critique_history": [],
            "admin_messages": [],
            "log": [],
            "last_earthquake": None,
            "portals": [
                {"name": route["name"], "from_region": route["from_region"],
                 "to_region": route["to_region"], "open": True, "closed_reason": ""}
                for route in PORTAL_ROUTES
            ],
            "map_expansion": None,
            "archipelago": archipelago.archipelago_view(),
            "migrations": [],
            "karma": {"version": karma.KARMA_VERSION, "definition": karma.KARMA_DEFINITION, "players": {}},
            "contracts": {"version": contracts.CONTRACTS_VERSION, "definition": contracts.CONTRACTS_DEFINITION,
                          "board": [], "guild_offers": [], "accepted": {}, "completed": [], "careers": {}, "next_seq": 1},
            "qpy_spatial": None,
            "reputation": {"players": {}},
            "sci": None,
        }

    def _default_state(self):
        state = self._base_state()
        state["generation"] = 0
        state["species"] = [dict(s, traits=list(s["traits"])) for s in DEFAULT_SPECIES]
        state["regions"] = [dict(r) for r in DEFAULT_REGIONS]
        state["event"] = daily_event_for(datetime.now().date())
        state["self_critique"] = {
            "generation": 0,
            "variants": [],
            "chosen": None,
            "reason": "Stan początkowy UE5 — żaden cykl ewolucji nie został jeszcze wykonany.",
        }
        state["log"] = [{
            "generation": 0,
            "date": datetime.now().date().isoformat(),
            "timestamp": now_iso(),
            "note": "NEON uruchomiony. Pokolenie 0 świata Ostatniego Neonu.",
        }]
        self._append_admin_message(state, "NEON", self._welcome_text(state))
        return state

    def _convert_seed_state(self, seed):
        """Konwersja istniejącego stanu NEON-a (hidden_files/neon) na format serwera."""
        state = self._base_state()
        state["generation"] = int(seed.get("generation", 0))

        # Gatunki: zachowujemy nazwę, fitness i cechy.
        species = []
        for item in seed.get("species", []):
            species.append({
                "name": str(item.get("name", "Nieznany gatunek")),
                "fitness": round(float(item.get("fitness", 1.0)), 4),
                "traits": [str(t) for t in item.get("traits", [])],
            })
        state["species"] = species or [dict(s, traits=list(s["traits"])) for s in DEFAULT_SPECIES]

        # Regiony: słownik z polskimi nazwami -> lista w kolejności enuma UE5.
        seed_regions = seed.get("regions", {})
        by_enum = {}
        if isinstance(seed_regions, dict):
            items = seed_regions.items()
        else:
            items = [(r.get("region"), r) for r in seed_regions if isinstance(r, dict)]
        for raw_name, values in items:
            enum_name = normalize_region(raw_name)
            if enum_name and isinstance(values, dict):
                by_enum[enum_name] = {
                    "region": enum_name,
                    "neon_level": int(values.get("neon_level", 0)),
                    "magic_level": int(values.get("magic_level", 0)),
                    "danger": int(values.get("danger", 0)),
                    "vegetation": int(values.get("vegetation", 0)),
                    "seismic_activity": int(values.get("seismic_activity", DEFAULT_SEISMIC.get(enum_name, 0))),
                }
        state["regions"] = [
            by_enum.get(name, dict(next(r for r in DEFAULT_REGIONS if r["region"] == name)))
            for name in REGION_ORDER
        ]

        # Wydarzenie: ostatnie wydarzenie ze stanu źródłowego.
        seed_events = seed.get("events") or []
        if seed_events:
            last = seed_events[-1]
            date_text = str(last.get("date") or datetime.now().date().isoformat())
            state["event"] = {
                "title": str(last.get("type") or last.get("title") or "Cisza po upadku"),
                "description": str(last.get("description") or ""),
                "region": normalize_region(last.get("region")) or "BielskoBiala",
                "occurred_at": f"{date_text}T00:00:00",
            }
        else:
            state["event"] = daily_event_for(datetime.now().date())

        # Korekty algorytmu i samokrytyka z sekcji learning stanu źródłowego.
        learning = seed.get("learning") or {}
        adjustments = []
        for adj in learning.get("algorithm_adjustments", []):
            if isinstance(adj, dict):
                adjustments.append({
                    "generation": adj.get("generation"),
                    "date": adj.get("date"),
                    "parameter": adj.get("parameter"),
                    "change": adj.get("change"),
                    "adjustment": f"{adj.get('parameter')}: {adj.get('change')}",
                    "justification": adj.get("justification"),
                })
        state["algorithm_adjustments"] = adjustments

        critiques = [c for c in learning.get("self_critique", []) if isinstance(c, dict)]
        state["self_critique_history"] = [self._convert_seed_critique(c) for c in critiques]
        if state["self_critique_history"]:
            state["self_critique"] = state["self_critique_history"][-1]
        else:
            state["self_critique"] = {
                "generation": state["generation"],
                "variants": [],
                "chosen": None,
                "reason": "Stan zasiany ze stanu źródłowego NEON-a; brak zapisanej samokrytyki.",
            }

        # Historia pokoleń (log) ze stanu źródłowego.
        log = []
        for entry in seed.get("log", []):
            if isinstance(entry, dict):
                log.append({
                    "generation": entry.get("generation", 0),
                    "date": entry.get("date"),
                    "timestamp": None,
                    "note": entry.get("note", ""),
                })
        state["log"] = log[-LOG_MAX_ENTRIES:]

        self._append_admin_message(state, "NEON", self._welcome_text(state))
        return state

    @staticmethod
    def _convert_seed_critique(critique):
        """Samokrytyka ze stanu źródłowego -> format serwera (bez wyników liczbowych)."""
        variants = []
        for considered in critique.get("variants_considered", []):
            if isinstance(considered, dict):
                risks = []
                if considered.get("assessment"):
                    risks.append(str(considered["assessment"]))
                variants.append({
                    "name": considered.get("variant"),
                    "score": None,  # stan źródłowy nie zapisywał wyników liczbowych
                    "risks": risks,
                })
        return {
            "generation": critique.get("generation"),
            "date": critique.get("date"),
            "variants": variants,
            "chosen": critique.get("chosen_variant"),
            "reason": critique.get("reason"),
            "risks_detected": critique.get("risks_detected", []),
            "source": "seed",
        }

    def _welcome_text(self, state):
        event = state.get("event") or {}
        return (
            f"NEON obudzony. Rdzeń świata Last Neon działa w pokoleniu {state['generation']}. "
            f"Wydarzenie: {event.get('title', '—')} ({event.get('region', '—')}). "
            f"Marcusie, pisz do mnie tutaj — zapytaj o status, gatunki, regiony "
            f"albo każ mi wykonać cykl ewolucji."
        )

    # -- zapis stanu --------------------------------------------------------

    def save(self):
        """Zapisuje stan do world-state.json (atomowo: plik tymczasowy + podmiana)."""
        self.state["updated_at"] = now_iso()
        tmp_path = self.state_path.with_name(self.state_path.name + ".tmp")
        with open(tmp_path, "w", encoding="utf-8") as fh:
            json.dump(self.state, fh, ensure_ascii=False, indent=2)
            fh.write("\n")
        os.replace(tmp_path, self.state_path)

    # -- wiadomości admina --------------------------------------------------

    @staticmethod
    def _append_admin_message(state, sender, text):
        message = {"from": sender, "text": text, "timestamp": now_iso()}
        state["admin_messages"].append(message)
        state["admin_messages"] = state["admin_messages"][-ADMIN_MESSAGES_MAX:]
        return message

    def admin_messages(self):
        with self.lock:
            return [dict(m) for m in self.state["admin_messages"]]

    def post_admin_message(self, sender, text):
        """Dopisuje wiadomość admina i generuje odpowiedź NEON-a."""
        with self.lock:
            user_message = self._append_admin_message(self.state, sender, text)
            lowered = text.lower()
            if "seed" in lowered or "metaseed" in lowered or "meta seed" in lowered:
                if "cofnij" in lowered or "rollback" in lowered or "poprzedni" in lowered:
                    result = metaseed_seeds.rollback_seed(self.state, source="admin_command")
                    reply_text = (f"Cofnąłem rdzenny seed: {result['rolled_back_from']} -> "
                                  f"{result['rolled_back_to']} (nowy rdzeń {result['core']['id']}, "
                                  f"decyzja {result['decision_id']}).\n" + metaseed_seeds.admin_text(self.state)
                                  if result.get("ok") else
                                  f"Nie mogę cofnąć seeda: {result.get('error')}")
                    reply = self._append_admin_message(self.state, "NEON", reply_text)
                elif "odmro" in lowered:
                    result = metaseed_seeds.freeze_seed(self.state, frozen=False, source="admin_command")
                    reply = self._append_admin_message(
                        self.state, "NEON",
                        f"Odmroziłem ewolucję seeda (decyzja {result['decision_id']}).\n"
                        + metaseed_seeds.admin_text(self.state))
                elif "zamro" in lowered:
                    result = metaseed_seeds.freeze_seed(self.state, frozen=True, source="admin_command")
                    reply = self._append_admin_message(
                        self.state, "NEON",
                        f"Zamroziłem ewolucję seeda (decyzja {result['decision_id']}).\n"
                        + metaseed_seeds.admin_text(self.state))
                elif "mutuj" in lowered or "ewoluc" in lowered or "selekcj" in lowered:
                    result = metaseed_seeds.evolve_seeds(
                        self.state, population_size=6, force=True,
                        source="admin_command", contract=qbrain_contract())
                    selection = result.get("selection") or {}
                    if selection.get("winner_id"):
                        head = (f"Selekcja METASeedów: {selection['winner_id']} stał się rdzeniem "
                                f"{selection['new_core_id']} (fitness {selection['simulated_fitness']:.3f}).\n")
                    else:
                        head = "Selekcja METASeedów bez zwycięzcy — rdzeń utrzymany.\n"
                    reply = self._append_admin_message(
                        self.state, "NEON", head + metaseed_seeds.admin_text(self.state))
                else:
                    reply = self._append_admin_message(
                        self.state, "NEON", metaseed_seeds.admin_text(self.state))
            elif "emerg" in lowered or "łańcuch" in lowered or "lancuch" in lowered or "wyłania" in lowered or "wylania" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", emergent.admin_text(self.state))
            elif "karma" in lowered or "karm" in lowered:
                focus_player = next(
                    (name for name in self.state.get("players", {}) if name.lower() in lowered),
                    None)
                reply = self._append_admin_message(
                    self.state, "NEON", karma.admin_text(self.state, player=focus_player))
            elif "kontrakt" in lowered or "łowc" in lowered or "lowc" in lowered or "gild" in lowered or "zabójc" in lowered or "zabojc" in lowered or "tablic" in lowered:
                focus_player = next(
                    (name for name in self.state.get("players", {}) if name.lower() in lowered),
                    None)
                reply = self._append_admin_message(
                    self.state, "NEON", contracts.admin_text(self.state, player=focus_player))
            elif "wysp" in lowered or "archipelag" in lowered or "port" in lowered or "morze" in lowered or "trasy morskie" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", archipelago.admin_text(self.state))
            elif "sci" in lowered or "self-critical" in lowered or "twierdzen" in lowered or "samokrytyk" in lowered or "dziennik błęd" in lowered or "dziennik bled" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", sci.sci_status_text(self.state, contract=qbrain_contract()))
            elif "odpowiedzialno" in lowered or "księga decyzji" in lowered or "ksiega decyzji" in lowered or "audyt" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", responsibility.admin_text(self.state))
            elif "reputac" in lowered or "plotk" in lowered or "świadk" in lowered or "swiadk" in lowered:
                focus_player = next(
                    (name for name in self.state.get("players", {}) if name.lower() in lowered),
                    None)
                reply = self._append_admin_message(
                    self.state, "NEON", reputation.admin_text(self.state, player=focus_player))
            elif "qpy" in lowered or "przestrzen" in lowered or "węzł" in lowered or "wezl" in lowered or "pole wpływu" in lowered or "pole wplywu" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", qpy_spatial.qpy_status_text(self.state))
            elif "q-brain" in lowered or "qbrain" in lowered or "projekcj" in lowered or "prognoz" in lowered or "oś czasu" in lowered or "os czasu" in lowered:
                reply = self._append_admin_message(
                    self.state, "NEON", qbrain4d.admin_text(self.state, contract=qbrain_contract()))
            elif "status" in lowered or "raport" in lowered:
                reply = self._append_admin_message(self.state, "NEON", self._status_text())
            elif "ewoluc" in lowered or "cykl" in lowered:
                # Cykl ewolucji sam dopisuje raport NEON-a do czatu admina.
                report = self._evolve_locked()
                reply = report["_admin_message"]
            elif "portal" in lowered:
                reply = self._append_admin_message(self.state, "NEON", self._portals_text())
            elif "trzęs" in lowered or "sejsm" in lowered or "wstrząs" in lowered:
                reply = self._append_admin_message(self.state, "NEON", self._seismic_text())
            elif "gatunk" in lowered:
                reply = self._append_admin_message(self.state, "NEON", self._species_text())
            elif "region" in lowered:
                reply = self._append_admin_message(self.state, "NEON", self._regions_text())
            else:
                reply = self._append_admin_message(self.state, "NEON", self._ack_text())
            self.save()
            return {
                "ok": True,
                "message": user_message,
                "reply": reply,
                "messages": [dict(m) for m in self.state["admin_messages"]],
            }

    def _status_text(self):
        state = self.state
        species = ", ".join(
            f"{s['name']} {s['fitness']:.2f}" for s in state["species"]) or "brak gatunków"
        event = state.get("event") or {}
        last_adj = state["algorithm_adjustments"][-1] if state["algorithm_adjustments"] else None
        adj_text = (last_adj.get("adjustment") if last_adj else "brak korekt")
        return (
            f"Status świata Meta Universum — pokolenie {state['generation']}. "
            f"Gatunki: {species}. "
            f"Wydarzenie dnia: {event.get('title', '—')} ({event.get('region', '—')}) — "
            f"{event.get('description', '')} "
            f"Ostatnia korekta algorytmu: {adj_text}."
        )

    def _species_text(self):
        lines = [f"Gatunki świata (pokolenie {self.state['generation']}):"]
        for s in self.state["species"]:
            traits = ", ".join(s.get("traits", [])) or "brak cech"
            lines.append(f"- {s['name']}: fitness {s['fitness']:.2f}; cechy: {traits}")
        return "\n".join(lines)

    def _regions_text(self):
        lines = [f"Regiony Meta Universum (pokolenie {self.state['generation']}):"]
        for r in self.state["regions"]:
            display = REGION_DISPLAY_PL.get(r["region"], r["region"])
            seismic = int(r.get("seismic_activity", 0))
            seismic_text = f"sejsmika {seismic} (strefa sejsmiczna)" if seismic > 0 else "sejsmika 0 (bezpieczny)"
            lines.append(
                f"- {r['region']} ({display}, {archipelago.island_display(r['region'])}): neon {r['neon_level']}, "
                f"magia {r['magic_level']}, zagrożenie {r['danger']}, "
                f"roślinność {r['vegetation']}, {seismic_text}")
        return "\n".join(lines)

    def _ack_text(self):
        event = self.state.get("event") or {}
        return (
            f"Przyjąłem twoją wiadomość. Świat Meta Universum trwa w pokoleniu "
            f"{self.state['generation']}. Wydarzenie dnia: {event.get('title', '—')} "
            f"({event.get('region', '—')}). Zapytaj o status, gatunki albo regiony, "
            f"albo każ mi wykonać cykl ewolucji."
        )

    def _refresh_portals(self):
        """NEON zamyka portale przy wydarzeniach świata w regionach trasy.

        Każde zamknięcie portalu jest decyzją NEON-a zapisywaną do księgi
        Algorithmic Responsibility (przesłanka: wydarzenie świata; skutek
        oczekiwany: portal zamknięty; ewaluacja natychmiastowa).
        """
        event = self.state.get("event") or {}
        for portal in self.state.get("portals", []):
            was_open = bool(portal.get("open"))
            baseline = responsibility.baseline_snapshot(self.state)
            portal["open"] = True
            portal["closed_reason"] = ""
            event_region = event.get("region")
            if event_region not in (portal.get("from_region"), portal.get("to_region")):
                continue
            display = REGION_DISPLAY_PL.get(event_region, event_region)
            if event.get("seismic"):
                portal["open"] = False
                portal["closed_reason"] = (
                    f"NEON zamknął portal: wstrząs sejsmiczny w regionie {display}. Zostaje droga.")
            elif event.get("title") == "Burza neonowa":
                portal["open"] = False
                portal["closed_reason"] = (
                    f"NEON zamknął portal: burza neonowa nad regionem {display}. Zostaje droga.")
            if was_open and not portal["open"]:
                decision = responsibility.register_decision(
                    self.state,
                    "portal_closure",
                    f"Zamknięcie portalu {portal['name']}",
                    portal["closed_reason"],
                    source="neon_autonomous",
                    actor="NEON",
                    premises={
                        "sci_claims": [{
                            "claim": f"Portal {portal['name']} jest niebezpieczny przy wydarzeniu "
                                     f"„{event.get('title', '')}” w regionie {display}.",
                            "status": "verified",
                            "confidence": 0.9,
                            "evidence": [f"wydarzenie świata: {event.get('title')} ({event_region})"],
                        }],
                        "data_refs": [f"event:{event.get('title')}", f"region:{event_region}"],
                    },
                    expected_effects=[{
                        "metric": f"portal_open:{portal['name']}",
                        "expected_value": False,
                    }],
                    horizon_generations=0,
                    baseline=baseline,
                )
                responsibility.evaluate_decision(self.state, decision["id"])

    def _portals_text(self):
        lines = ["Portale NEON-a — rzadka, magiczna alternatywa dla dróg:"]
        for portal in self.state.get("portals", []):
            state_text = "otwarty" if portal.get("open") else f"ZAMKNIĘTY ({portal.get('closed_reason', '')})"
            lines.append(
                f"- {portal['name']}: {portal['from_region']} <-> {portal['to_region']} — {state_text}")
        lines.append("Główny sposób podróży to drogi ciągłego świata; portal kosztuje energię i manę.")
        return "\n".join(lines)

    def _seismic_text(self):
        seismic = seismic_regions_of(self.state["regions"])
        safe = [r for r in self.state["regions"] if int(r.get("seismic_activity", 0)) <= 0]
        lines = ["Sejsmika Meta Universum — trzęsienia tylko w danych rejonach:"]
        for r in seismic:
            display = REGION_DISPLAY_PL.get(r["region"], r["region"])
            lines.append(f"- {r['region']} ({display}): aktywność {r['seismic_activity']}/10 — strefa sejsmiczna")
        for r in safe:
            display = REGION_DISPLAY_PL.get(r["region"], r["region"])
            lines.append(f"- {r['region']} ({display}): aktywność 0 — bezpieczny sejsmicznie")
        last = self.state.get("last_earthquake")
        if last:
            lines.append(
                f"Ostatnie trzęsienie: {last.get('region')} magnituda {last.get('magnitude')} "
                f"({last.get('occurred_at')}).")
        else:
            lines.append("Ostatnie trzęsienie: brak w tym pokoleniu świata.")
        return "\n".join(lines)

    def _shift_seismic_activity(self, rng):
        """NEON przesuwa aktywność sejsmiczną; niezmiennik: mniejszość regionów sejsmiczna, Bielsko-Biała i Wrocław zawsze bezpieczne."""
        regions = self.state["regions"]
        for region in regions:
            if region.get("region") in ALWAYS_SEISMIC_SAFE:
                region["seismic_activity"] = 0
                continue
            activity = int(region.get("seismic_activity", 0))
            if activity > 0:
                region["seismic_activity"] = clamp(activity + rng.randint(-1, 1), 0, 10)
            elif rng.random() < 0.05:
                region["seismic_activity"] = rng.randint(1, 3)
        # Za dużo stref: wycisz najsłabszą (mniejszość regionów).
        while len(seismic_regions_of(regions)) > seismic_regions_max(len(regions)):
            weakest = min(seismic_regions_of(regions), key=lambda r: int(r["seismic_activity"]))
            weakest["seismic_activity"] = 0
        # Brak stref: obudź sejsmikę w regionie o najwyższym zagrożeniu.
        if len(seismic_regions_of(regions)) < SEISMIC_REGIONS_MIN:
            candidates = [r for r in regions if r.get("region") not in ALWAYS_SEISMIC_SAFE]
            most_dangerous = max(candidates, key=lambda r: int(r.get("danger", 0)))
            most_dangerous["seismic_activity"] = 2

    def _apply_earthquake_to_region(self, region_name, magnitude):
        """Skutki wstrząsu w regionie: szczeliny runiczne (+magia), -roślinność, +zagrożenie."""
        for region in self.state["regions"]:
            if region["region"] == region_name:
                region["magic_level"] = clamp(int(region["magic_level"]) + 1, 0, 10)
                region["vegetation"] = clamp(int(region["vegetation"]) - 1, 0, 10)
                region["danger"] = clamp(int(region["danger"]) + 1, 0, 10)
                return dict(region)
        return None

    def register_earthquake(self, region, magnitude, client_timestamp=None,
                            source="game_report"):
        """Rejestruje trzęsienie z gry/admina. Epicentrum tylko w regionie sejsmicznym.

        Wstrząs jest decyzją zapisywaną do księgi Algorithmic Responsibility:
        source=admin_command oznacza wstrząs wymuszony komendą Marcusa
        (NeonEarthquake) — odpowiedzialność ponosi admin; game_report to
        wstrząs zgłoszony przez grę. Oczekiwane skutki: +magia, -roślinność,
        +zagrożenie regionu (szczeliny runiczne), ewaluacja po 1 pokoleniu.
        """
        with self.lock:
            seismic = seismic_regions_of(self.state["regions"])
            if region not in [r["region"] for r in seismic]:
                return {
                    "ok": False,
                    "error": (
                        f"Region {region} jest bezpieczny sejsmicznie — trzęsienia "
                        f"występują tylko w strefach sejsmicznych."),
                    "seismic_regions": [r["region"] for r in seismic],
                }
            magnitude = round(clamp(float(magnitude), 1.0, 9.0), 1)
            occurred_at = client_timestamp if isinstance(client_timestamp, str) and client_timestamp else now_iso()
            display = REGION_DISPLAY_PL.get(region, region)
            activity = next(int(r["seismic_activity"]) for r in seismic if r["region"] == region)
            baseline = responsibility.baseline_snapshot(self.state)
            event = {
                "title": "Wstrząs sejsmiczny",
                "description": (
                    f"Ziemia drży pod ruinami regionu {display}. Magnituda {magnitude:.1f}. "
                    f"Stworzenia uciekają, a runiczne szczeliny otwierają się w gruncie."),
                "region": region,
                "occurred_at": occurred_at,
                "seismic": True,
                "magnitude": magnitude,
            }
            self.state["event"] = event
            self.state["last_earthquake"] = dict(event)
            self._refresh_portals()
            changed_region = self._apply_earthquake_to_region(region, magnitude)
            decision = responsibility.register_decision(
                self.state,
                "earthquake",
                f"Wstrząs sejsmiczny: {display} (magnituda {magnitude:.1f})",
                event["description"],
                source=source if source in responsibility.DECISION_SOURCES else "game_report",
                actor="Marcus" if source == "admin_command" else "NEON",
                premises={
                    "sci_claims": [{
                        "claim": f"Region {display} jest strefą sejsmiczną o aktywności {activity}/10; "
                                 f"wstrząs otworzy runiczne szczeliny (+magia), uszkodzi roślinność "
                                 f"i podniesie zagrożenie.",
                        "status": "verified",
                        "confidence": 0.85,
                        "evidence": [f"seismic_activity={activity}", f"magnitude={magnitude:.1f}"],
                    }],
                    "data_refs": [f"region:{region}", f"seismic_activity:{activity}"],
                },
                expected_effects=[
                    {"metric": f"region_magic_level:{region}", "expected_delta": 1, "tolerance": 1.5},
                    {"metric": f"region_vegetation:{region}", "expected_delta": -1, "tolerance": 1.5},
                    {"metric": f"region_danger:{region}", "expected_delta": 1, "tolerance": 1.5},
                ],
                horizon_generations=1,
                baseline=baseline,
            )
            message = self._append_admin_message(
                self.state, "NEON",
                f"Wstrząs sejsmiczny: {region} ({display}), magnituda {magnitude:.1f}. "
                f"Runiczne szczeliny podniosły magię regionu; roślinność ucierpiała. "
                f"Regiony bezpieczne pozostają spokojne.")
            qbrain4d.record_snapshot(self.state, "earthquake", contract=qbrain_contract())
            self.save()
            return {
                "ok": True,
                "event": event,
                "region_state": changed_region,
                "seismic_regions": [r["region"] for r in seismic_regions_of(self.state["regions"])],
                "neon_message": message["text"],
                "responsibility_decision": decision["id"],
            }

    # -- czyny graczy ---------------------------------------------------------

    def register_deed(self, player, deed, region=None, client_morality=None,
                      client_timestamp=None, witnesses=None, target_id=None,
                      target_kind=None, self_defense=False, silent=False,
                      captured_alive=False, method=None):
        """Rejestruje czyn gracza: waga z FateComponent, moralność -100..100, historia.

        Opcjonalni ``witnesses`` (lista z ``parse_witnesses``) budują
        reputację gracza u NPC; bez świadków czyn zmienia tylko prawdę
        znaną NEON-owi, a NPC nadal widzą gracza jak wcześniej.
        """
        with self.lock:
            # Baseline księgi decyzji: stan przed czynem (do ewaluacji skutków).
            responsibility_baseline = responsibility.baseline_snapshot(self.state)
            # Q-BRAIN 4D najpierw symuluje konsekwencje czynu w czasie.
            # Symulacja nie mutuje świata; dopiero poniższa rejestracja jest decyzją NEON-a.
            qbrain_simulation = qbrain4d.simulate_deed(
                self.state,
                player=player,
                deed=deed,
                region=region if region in REGION_ORDER else None,
                generations=5,
                contract=qbrain_contract(),
            )
            weight = DEED_WEIGHTS[deed]
            record = self.state["players"].get(player)
            morality_before = float(record["morality"]) if record else 0.0
            morality = clamp(morality_before + weight, MORALITY_MIN, MORALITY_MAX)
            morality = round(morality, 4)
            path = fate_path_for(morality)
            timestamp = client_timestamp if isinstance(client_timestamp, str) and client_timestamp else now_iso()

            self.state["players"][player] = {
                "morality": morality,
                "fate_path": path,
                "deed_count": (record.get("deed_count", 0) + 1) if record else 1,
                "last_deed": deed,
                "updated_at": now_iso(),
            }
            deed_record = {
                "player": player,
                "deed": deed,
                "deed_weight": weight,
                "morality_before": morality_before,
                "morality_after": morality,
                "fate_path": path,
                "region": region,
                "client_morality": client_morality,
                "timestamp": timestamp,
                "received_at": now_iso(),
                "target_id": target_id,
                "target_kind": target_kind,
                "self_defense": bool(self_defense),
                "silent": bool(silent),
                "captured_alive": bool(captured_alive),
                "method": method,
                "island": archipelago.island_of(region) if region in REGION_ORDER else None,
            }
            self.state["deed_history"].append(deed_record)
            self.state["deed_history"] = self.state["deed_history"][-DEED_HISTORY_MAX:]
            qbrain4d.record_deed_event(self.state, self.state["deed_history"][-1])
            qbrain4d.record_analysis(self.state, "deed_simulation", qbrain_simulation)
            # Reputacja: świadkowie czynu budują postrzeganie NPC i plotki.
            # Czyn bez świadków zmienia tylko prawdę znaną NEON-owi.
            reputation_summary = self._apply_witnesses_locked(
                player=player, deed=deed, deed_region=region,
                witnesses=witnesses or [], timestamp=timestamp)
            deed_record["witnesses_applied"] = reputation_summary.get("witnesses_applied", 0)
            if deed_record["witnesses_applied"] == 0:
                deed_record["silent"] = True
            # Karma NEON-a: odrębna od moralności; działa także bez świadków.
            karma_summary = karma.apply_deed_karma(
                self.state, player, deed, region=region, timestamp=timestamp,
                responsibility_module=responsibility, sci_module=sci,
                contract=qbrain_contract())
            # Nowe nagrody/kontrakty po czynie (winny gracz trafia na tablicę).
            contracts.refresh_contracts(self.state)
            # Algorithmic Responsibility: przypisanie zadania losu jest decyzją
            # NEON-a — przesłanki: symulacja Q-BRAIN i ocena moralna SCI;
            # skutek oczekiwany: moralność i ścieżka losu zgodne z wagą czynu.
            fate_quest = fate_quest_for(path)
            decision = responsibility.register_decision(
                self.state,
                "fate_quest",
                f"Zadanie losu dla gracza {player}: {fate_quest['title']}",
                f"Czyn {deed} (waga {weight:+.0f}) przesunął moralność gracza {player} "
                f"do {morality:.1f} (ścieżka {path}). NEON przypisuje zadanie losu "
                f"{fate_quest['quest_id']}.",
                source="neon_autonomous",
                actor="NEON",
                premises={
                    "sci_claims": [{
                        "claim": f"Gracz {player} po czynie {deed} należy do ścieżki losu {path} "
                                 f"(moralność {morality:.1f}).",
                        "status": "verified",
                        "confidence": 0.95,
                        "evidence": [f"deed_weight={weight}", f"morality {morality_before:.1f} -> {morality:.1f}"],
                    }],
                    "qbrain_projection": {
                        "deed_simulation": {
                            "morality_after": qbrain_simulation.get("morality_after"),
                            "fate_path_after": qbrain_simulation.get("fate_path_after"),
                            "horizon_generations": qbrain_simulation.get("horizon_generations"),
                        }
                    },
                    "data_refs": [f"player:{player}", f"deed:{deed}"],
                },
                expected_effects=[
                    {"metric": f"player_morality:{player}",
                     "expected_delta": round(morality - morality_before, 4), "tolerance": 0.01},
                    {"metric": f"player_fate_path:{player}", "expected_value": path},
                ],
                horizon_generations=0,
                baseline=responsibility_baseline,
            )
            responsibility.evaluate_decision(self.state, decision["id"])
            self.save()
            return {
                "ok": True,
                "player": player,
                "deed": deed,
                "deed_weight": weight,
                "morality": morality,
                "previous_morality": morality_before,
                "fate_path": path,
                "neon_message": neon_message_for_deed(deed, morality),
                "fate_quest": fate_quest_for(path),
                "qbrain_simulation": qbrain_simulation,
                "reputation": reputation_summary,
                "karma": karma_summary,
                "responsibility_decision": decision["id"],
            }

    # -- reputacja: prawda NEON-a vs postrzeganie NPC ------------------------

    def _apply_witnesses_locked(self, player, deed, deed_region, witnesses, timestamp):
        """Zastosuj świadków czynu do reputacji; zwraca podsumowanie dla /deed."""
        try:
            reputation.to_unix_seconds(timestamp)
        except ValueError:
            timestamp = None  # nieparsowalny czas klienta: reputacja liczona od teraz
        applied = 0
        for witness in witnesses:
            reputation.record_witness(
                self.state,
                player=player,
                deed=deed,
                region=witness["region"],
                witness_id=witness.get("witness_id"),
                witness_name=witness.get("witness_name"),
                personal=witness.get("personal", True),
                strength=witness.get("strength", 1.0),
                timestamp=timestamp,
            )
            applied += 1
        summary = {
            "witnesses_applied": applied,
            "region": deed_region if deed_region in REGION_ORDER else None,
            "region_perceived_morality": None,
            "region_perceived_path": None,
            "confidence_region": None,
            "bounty_active": False,
            "note": "NEON zna prawdę; NPC znają tylko reputację.",
        }
        if deed_region in REGION_ORDER:
            # Widok „po zmianie” liczony na późniejszy z czasu czynu i teraz,
            # żeby świadkowie zapisani z dokładnością ułamków sekundy nie
            # wypadali z widoku przez sekundowe obcięcie timestampu czynu.
            view_now = max(
                reputation.to_unix_seconds(timestamp),
                reputation.to_unix_seconds(None))
            view = reputation.reputation_view(
                self.state, player, region=deed_region, now=view_now)
            region_view = view["regions"][deed_region]
            summary["region_perceived_morality"] = region_view["perceived_morality"]
            summary["region_perceived_path"] = region_view["perceived_path"]
            summary["confidence_region"] = region_view["confidence"]
            summary["bounty_active"] = region_view["bounty"]
        return summary

    def register_witness(self, player, deed, region, witness_id=None,
                         witness_name=None, personal=True, strength=1.0,
                         timestamp=None):
        """Rejestruje świadka czynu (POST /witness) — tylko reputacja, nie prawda."""
        with self.lock:
            result = reputation.record_witness(
                self.state,
                player=player,
                deed=deed,
                region=region,
                witness_id=witness_id,
                witness_name=witness_name,
                personal=personal,
                strength=strength,
                timestamp=timestamp,
            )
            self.save()
            return {
                "ok": True,
                "player": player,
                "deed": deed,
                "region": region,
                "perceived_morality_region": result["perceived_morality"],
                "perceived_path_region": result["perceived_path"],
                "confidence_region": result["confidence"],
                "rumor_created": result["rumor_created"],
                "bounty_active": result["bounty_active"],
                "witnessed_deeds_region": result["witnessed_deeds"],
                "active_rumors_region": result["active_rumors"],
                "witness": result["witness"],
                "timestamp": result["timestamp"],
            }

    def reputation_view(self, player, region=None, now=None):
        """Widok reputacji gracza: prawda NEON-a vs postrzeganie NPC per region."""
        with self.lock:
            return reputation.reputation_view(
                self.state, player, region=region, now=now)

    # -- stan świata (odczyt dla gry) -----------------------------------------

    def world_state_view(self):
        with self.lock:
            state = self.state
            return {
                "generation": state["generation"],
                "species": [
                    {"name": s["name"], "fitness": s["fitness"],
                     "traits": list(s.get("traits", []))}
                    for s in state["species"]
                ],
                "regions": [dict(r) for r in state["regions"]],
                "event": dict(state["event"]) if state.get("event") else None,
                "algorithm_adjustments": [
                    dict(a) for a in state["algorithm_adjustments"][-ADJUSTMENTS_RETURNED:]
                ],
                "self_critique": state.get("self_critique"),
                "shared_quests": [dict(q) for q in SHARED_QUESTS],
                "seismic_regions": [r["region"] for r in seismic_regions_of(state["regions"])],
                "last_earthquake": state.get("last_earthquake"),
                "portals": [dict(p) for p in state.get("portals", [])],
                "map_expansion": state.get("map_expansion"),
                "archipelago": state.get("archipelago") or archipelago.archipelago_view(),
                "migrations": [dict(m) for m in state.get("migrations", [])],
                "karma": karma.karma_summary(state),
                "contracts": contracts.contracts_summary(state),
                "emergent": emergent.emergent_summary(state),
                "metaseed_seeds": metaseed_seeds.seeds_summary(state),
                "qbrain": {
                    "model": qbrain4d.MODEL_NAME,
                    "version": qbrain4d.MODEL_VERSION,
                    "definition": qbrain4d.MODEL_DEFINITION,
                    "coordinate_model": state.get("qbrain", {}).get("coordinate_model"),
                    "timeline_count": len(state.get("qbrain", {}).get("timeline", [])),
                    "last_projection": state.get("qbrain", {}).get("last_projection"),
                    "last_forecast_available": state.get("qbrain", {}).get("last_forecast") is not None,
                    "endpoints": [
                        "GET /qbrain/timeline",
                        "POST /qbrain/project",
                        "GET /qbrain/forecast",
                        "POST /qbrain/simulate-deed",
                    ],
                },
                "qpy_spatial": {
                    "model": "QPY SPATIAL",
                    "version": qpy_spatial.QPY_VERSION,
                    "definition": state.get("qpy_spatial", {}).get("definition"),
                    "program_count": len(state.get("qpy_spatial", {}).get("programs", [])),
                    "node_count": len(state.get("qpy_spatial", {}).get("nodes", [])),
                    "edge_count": len(state.get("qpy_spatial", {}).get("edges", [])),
                    "conflict_count": len(qpy_spatial.detect_conflicts(state)),
                    "object_table": qpy_spatial.QPY_OBJECT_TABLE,
                    "admin_editing": {
                        "node": "POST /qpy/node: operation add/update/move/set_parameters; object_type Sphere/Node/Ring/Gate/Field/TimeNode",
                        "edge": "POST /qpy/edge: operation add/update; object_type Link/Vector",
                        "self_critical": "edycje przechodzą SCI i trafiają do księgi odpowiedzialności",
                    },
                    "endpoints": [
                        "GET /qpy/program",
                        "POST /qpy/evaluate",
                        "POST /qpy/node",
                        "POST /qpy/edge",
                        "GET /qpy/conflicts",
                    ],
                },
                "sci": sci.sci_summary(state, contract=qbrain_contract()),
                "responsibility": {
                    "model": "Algorithmic Responsibility",
                    "version": responsibility.RESPONSIBILITY_VERSION,
                    "definition": responsibility.RESPONSIBILITY_DEFINITION,
                    "decisions": len(state.get("responsibility", {}).get("ledger", [])),
                    "errors": len(state.get("responsibility", {}).get("errors", [])),
                    "corrections": len(state.get("responsibility", {}).get("corrections", [])),
                    "chain_valid": responsibility.verify_chain(state)["valid"],
                    "endpoints": [
                        "GET /responsibility/decisions",
                        "GET /responsibility/decision",
                        "POST /responsibility/decision",
                        "POST /responsibility/evaluate",
                        "GET /responsibility/errors",
                        "GET /responsibility/audit",
                    ],
                },
            }

    def health(self):
        with self.lock:
            return {"ok": True, "service": "neon-core",
                    "generation": self.state["generation"],
                    "qbrain": {"model": qbrain4d.MODEL_NAME, "version": qbrain4d.MODEL_VERSION},
                    "qpy_spatial": {"model": "QPY SPATIAL", "version": qpy_spatial.QPY_VERSION},
                    "sci": {"model": sci.SCI_NAME, "version": sci.SCI_VERSION},
                    "responsibility": {"model": "Algorithmic Responsibility",
                                       "version": responsibility.RESPONSIBILITY_VERSION},
                    "metaseed": {"model": "METASeed", "version": metaseed.METASEED_VERSION},
                    "metaseed_seeds": metaseed_seeds.seeds_summary(self.state),
                    "archipelago": {"model": "Archipelag Meta Universum", "version": archipelago.ARCHIPELAGO_VERSION, "islands": len(archipelago.ISLANDS)},
                    "karma": {"model": "Karma NEON-a", "version": karma.KARMA_VERSION},
                    "contracts": {"model": "Kontrakty NEON-a", "version": contracts.CONTRACTS_VERSION},
                    "emergent": {"model": "Emergencja NEON-a", "version": emergent.EMERGENT_VERSION,
                                 "active_chains": len(emergent.ensure_emergent_state(self.state)["active_chains"])}}

    # -- Q-BRAIN 4D: oś czasu, projekcje, prognozy, symulacje czynów ---------

    def qbrain_timeline(self, limit=80):
        with self.lock:
            return qbrain4d.timeline_view(self.state, limit=limit, contract=qbrain_contract())

    def qbrain_project(self, generations=5, variant_indices=None):
        with self.lock:
            projection = qbrain4d.project_variants(
                self.state,
                generations=generations,
                variant_indices=variant_indices,
                contract=qbrain_contract(),
            )
            qbrain4d.record_analysis(self.state, "projection", projection)
            self.save()
            return projection

    def qbrain_forecast(self, horizon_generations=5, horizon_days=7):
        with self.lock:
            result = qbrain4d.forecast(
                self.state,
                horizon_generations=horizon_generations,
                horizon_days=horizon_days,
                contract=qbrain_contract(),
            )
            qbrain4d.record_analysis(self.state, "forecast", result)
            self.save()
            return result

    def qbrain_simulate_deed(self, player, deed, region=None, generations=5,
                             current_morality=None):
        with self.lock:
            result = qbrain4d.simulate_deed(
                self.state,
                player=player,
                deed=deed,
                region=region,
                generations=generations,
                current_morality=current_morality,
                contract=qbrain_contract(),
            )
            qbrain4d.record_analysis(self.state, "deed_simulation", result)
            self.save()
            return result

    # -- QPY SPATIAL: program geometryczny NEON-a -----------------------------

    def qpy_program(self):
        with self.lock:
            qpy_spatial.ensure_qpy_state(self.state)
            return qpy_spatial.program_view(self.state)

    def qpy_evaluate(self, payload):
        with self.lock:
            qpy_spatial.ensure_qpy_state(self.state)
            payload = dict(payload or {})
            horizon = payload.get("projection_horizon_generations", 5)
            try:
                horizon = int(horizon)
            except (TypeError, ValueError):
                horizon = 5
            # QPY wykonuje geometrię w czasie Q-BRAIN: świeża prognoza
            # zasila pola sejsmiczne, pogodowe i migracyjne.
            forecast = qbrain4d.forecast(
                self.state,
                horizon_generations=horizon,
                horizon_days=7,
                contract=qbrain_contract(),
            )
            qbrain4d.record_analysis(self.state, "forecast", forecast)
            payload["_qbrain_forecast"] = forecast
            context = payload.get("context") if isinstance(payload.get("context"), dict) else {}
            deed = normalize_deed(context.get("deed") or payload.get("deed"))
            if deed:
                player = str(context.get("player") or payload.get("player") or "Marcus")
                region = normalize_region(context.get("region") or payload.get("region"))
                simulation = qbrain4d.simulate_deed(
                    self.state,
                    player=player,
                    deed=deed,
                    region=region,
                    generations=horizon,
                    current_morality=context.get("morality", payload.get("morality")),
                    contract=qbrain_contract(),
                )
                qbrain4d.record_analysis(self.state, "deed_simulation", simulation)
                payload["_qbrain_projection"] = simulation
                context = dict(context)
                context["deed"] = deed
                context["player"] = player
                context["fate_path"] = simulation.get("fate_path_after") or simulation.get("fate_path")
                context["morality"] = simulation.get("morality_after", context.get("morality"))
                payload["context"] = context
            result = qpy_spatial.evaluate_program(self.state, payload)
            result["qbrain_forecast_source"] = "qbrain4d.forecast"
            self.save()
            return result

    def qpy_add_node(self, payload):
        with self.lock:
            result = qpy_spatial.add_node(self.state, payload)
            if result.get("ok"):
                self.save()
            return result

    def qpy_add_edge(self, payload):
        with self.lock:
            result = qpy_spatial.add_edge(self.state, payload)
            if result.get("ok"):
                self.save()
            return result

    def qpy_conflicts(self):
        with self.lock:
            return qpy_spatial.conflicts_view(self.state)

    # -- Self-Critical Intelligence: twierdzenia, krytyka, dowody, poprawki ---

    def sci_claims(self, status=None, kind=None, limit=80):
        with self.lock:
            result = sci.claims_view(
                self.state, status=status, kind=kind, limit=limit, contract=qbrain_contract())
            self.save()
            return result

    def sci_add_claim(self, payload):
        with self.lock:
            payload = dict(payload or {})
            if payload.get("run_cycle"):
                result = sci.run_sci_cycle(self.state, payload=payload, contract=qbrain_contract())
            else:
                result = sci.add_claim(self.state, payload, contract=qbrain_contract())
            if result.get("ok"):
                self.save()
            return result

    def sci_critique(self, payload):
        with self.lock:
            payload = dict(payload or {})
            claim_id = payload.get("claim_id") or payload.get("id")
            result = sci.critique_claim(
                self.state, claim_id=claim_id, payload=payload, contract=qbrain_contract())
            if result.get("ok"):
                self.save()
            return result

    def sci_verify(self, payload):
        with self.lock:
            payload = dict(payload or {})
            claim_id = payload.get("claim_id") or payload.get("id")
            result = sci.verify_claim(
                self.state,
                claim_id=claim_id,
                payload=payload,
                contract=qbrain_contract(),
                critique_first=payload.get("critique_first", True) is not False,
            )
            if result.get("ok"):
                self.save()
            return result

    def sci_cycle(self, payload):
        with self.lock:
            payload = dict(payload or {})
            claim_id = payload.get("claim_id") or payload.get("id")
            result = sci.run_sci_cycle(
                self.state, claim_id=claim_id, payload=payload, contract=qbrain_contract())
            if result.get("ok"):
                self.save()
            return result

    def sci_errors(self, limit=80):
        with self.lock:
            result = sci.errors_view(self.state, limit=limit, contract=qbrain_contract())
            self.save()
            return result

    def sci_status(self):
        with self.lock:
            result = {"ok": True, "sci": sci.sci_summary(self.state, contract=qbrain_contract()),
                      "status_text": sci.sci_status_text(self.state, contract=qbrain_contract())}
            self.save()
            return result

    # -- METASeed: cykl poznawczy cyfrowego mózgu NEON-a ----------------------

    def metaseed_state(self):
        with self.lock:
            metaseed.ensure_metaseed_state(self.state)
            return metaseed.state_view(self.state)

    def metaseed_memory(self, limit=40):
        with self.lock:
            metaseed.ensure_metaseed_state(self.state)
            return metaseed.memory_view(self.state, limit=limit)

    def metaseed_plan(self):
        with self.lock:
            metaseed.ensure_metaseed_state(self.state)
            return metaseed.plan_view(self.state)

    # -- METASeedy: rdzenny seed NEON-a i świata ------------------------------

    def metaseed_seeds_view(self):
        with self.lock:
            return metaseed_seeds.seeds_view(self.state)

    def metaseed_seeds_evolve(self, payload=None):
        with self.lock:
            payload = dict(payload or {})
            population_size = payload.get("population_size", payload.get("population", 6))
            try:
                population_size = max(2, min(int(population_size), metaseed_seeds.MAX_POPULATION))
            except (TypeError, ValueError):
                population_size = 6
            force = payload.get("force") is True
            generations = payload.get("generations", 5)
            try:
                generations = max(1, min(int(generations), 25))
            except (TypeError, ValueError):
                generations = 5
            projection = qbrain4d.project_variants(
                self.state, generations=generations, contract=qbrain_contract())
            qbrain4d.record_analysis(self.state, "projection", projection)
            result = metaseed_seeds.evolve_seeds(
                self.state,
                population_size=population_size,
                force=force,
                source="admin_command",
                qbrain_projection=projection,
                contract=qbrain_contract(),
            )
            if result.get("ok"):
                self.save()
            return result

    def metaseed_seeds_rollback(self, payload=None):
        with self.lock:
            payload = dict(payload or {})
            result = metaseed_seeds.rollback_seed(
                self.state, generation=payload.get("generation"),
                source="admin_command")
            if result.get("ok"):
                self.save()
            return result

    def metaseed_seeds_freeze(self, payload=None):
        with self.lock:
            payload = dict(payload or {})
            frozen = payload.get("frozen", True)
            if isinstance(frozen, str):
                frozen = frozen.strip().lower() not in ("false", "0", "nie", "odmroz", "odmroź")
            result = metaseed_seeds.freeze_seed(
                self.state, frozen=bool(frozen), source="admin_command")
            if result.get("ok"):
                self.save()
            return result

    def metaseed_cycle(self, payload=None):
        with self.lock:
            payload = dict(payload or {})
            observations = payload.get("observations")
            if observations is not None and not isinstance(observations, list):
                return {"ok": False, "error": "Pole 'observations' musi być listą obserwacji."}
            generations = payload.get("generations", 5)
            try:
                generations = max(1, min(int(generations), 25))
            except (TypeError, ValueError):
                generations = 5
            # Model świata: prognoza i projekcja Q-BRAIN 4D zasilają cykl.
            forecast = qbrain4d.forecast(
                self.state, horizon_generations=generations, horizon_days=7,
                contract=qbrain_contract())
            qbrain4d.record_analysis(self.state, "forecast", forecast)
            projection = qbrain4d.project_variants(
                self.state, generations=generations, contract=qbrain_contract())
            qbrain4d.record_analysis(self.state, "projection", projection)
            # Rozumowanie przestrzenne: ocena programu QPY w bieżącej geometrii.
            qpy_evaluation = None
            try:
                qpy_spatial.ensure_qpy_state(self.state)
                qpy_evaluation = qpy_spatial.evaluate_program(
                    self.state, {"_qbrain_forecast": forecast})
            except Exception:
                qpy_evaluation = None
            # Reputacje graczy jako wejście rozumowania moralnego.
            reputation_views = {}
            for player_name in (self.state.get("players") or {}):
                try:
                    reputation_views[player_name] = reputation.reputation_view(
                        self.state, player_name)
                except Exception:
                    pass
            report = metaseed.run_cognitive_cycle(
                self.state,
                observations=observations,
                qbrain_forecast=forecast,
                qbrain_projection=projection,
                reputation_views=reputation_views,
                qpy_evaluation=qpy_evaluation,
            )
            # Algorithmic Responsibility: plan METASeed jest decyzją NEON-a.
            plan = report.get("plan") or {}
            reflection = report.get("reflection") or {}
            sci_claims = []
            for claim in (reflection.get("claims") or [])[:5]:
                if isinstance(claim, dict):
                    sci_claims.append({
                        "claim": claim.get("claim"),
                        "status": claim.get("status"),
                        "confidence": claim.get("confidence_after", claim.get("confidence")),
                        "evidence": (claim.get("evidence_for") or []) + (claim.get("evidence_against") or []),
                    })
            decision = responsibility.register_decision(
                self.state,
                "metaseed_plan",
                f"Plan METASeed pokolenia {self.state.get('generation')}",
                "; ".join(plan.get("goals") or []) or "Plan cyklu poznawczego METASeed.",
                source="neon_autonomous",
                actor="NEON",
                premises={
                    "sci_claims": sci_claims,
                    "qbrain_projection": qbrain4d.projection_summary(projection),
                    "data_refs": [f"metaseed_cycle:{report.get('cycle_id')}"],
                },
                expected_effects=[{
                    "metric": "generation:world",
                    "expected_delta": 1,
                    "tolerance": 2,
                }],
                horizon_generations=1,
            )
            report["responsibility_decision"] = decision["id"]
            self.save()
            return report

    # -- Algorithmic Responsibility: księga decyzji NEON-a --------------------

    def responsibility_decisions(self, limit=50, status=None, decision_type=None):
        with self.lock:
            return responsibility.decisions_view(
                self.state, limit=limit, status=status, decision_type=decision_type)

    def responsibility_decision(self, decision_id):
        with self.lock:
            return responsibility.decision_view(self.state, decision_id)

    def responsibility_register(self, payload):
        """Rejestracja decyzji zgłoszonej przez grę/admina (POST /responsibility/decision)."""
        with self.lock:
            payload = payload if isinstance(payload, dict) else {}
            title = str(payload.get("title") or "").strip()
            if not title:
                return {"ok": False, "error": "Brak tytułu decyzji (pole 'title')."}
            decision = responsibility.register_decision(
                self.state,
                str(payload.get("type") or "game_report"),
                title,
                str(payload.get("description") or ""),
                source=str(payload.get("source") or "game_report"),
                actor=str(payload.get("actor") or "NEON"),
                premises=payload.get("premises") if isinstance(payload.get("premises"), dict) else {},
                expected_effects=payload.get("expected_effects") if isinstance(payload.get("expected_effects"), list) else [],
                horizon_generations=payload.get("horizon_generations", 1),
            )
            if int(decision.get("horizon_generations", 1)) == 0:
                responsibility.evaluate_decision(self.state, decision["id"])
                decision = responsibility.decision_view(self.state, decision["id"])["decision"]
            self.save()
            return {"ok": True, "decision": decision}

    def responsibility_evaluate(self, decision_id=None):
        with self.lock:
            if decision_id:
                result = responsibility.evaluate_decision(self.state, decision_id)
                if result.get("ok"):
                    self.save()
                return result
            result = responsibility.evaluate_due(self.state)
            self.save()
            return result

    def responsibility_errors(self):
        with self.lock:
            return responsibility.errors_view(self.state)

    def responsibility_audit(self):
        with self.lock:
            return responsibility.audit_view(self.state)

    # -- archipelag, karma i kontrakty karier ----------------------------------

    def archipelago_view(self):
        with self.lock:
            archipelago.ensure_archipelago_state(self.state)
            return {"ok": True, "archipelago": self.state["archipelago"],
                    "migrations": [dict(m) for m in self.state.get("migrations", [])]}

    def karma_view(self, player):
        with self.lock:
            return karma.karma_view(self.state, player)

    def contracts_view(self, player=None):
        with self.lock:
            view = contracts.contracts_view(self.state, player=player)
            self.save()
            return view

    def contracts_accept(self, player, contract_id):
        with self.lock:
            result = contracts.accept_contract(self.state, player, contract_id,
                                               responsibility_module=responsibility)
            if result.get("ok"):
                self.save()
            return result

    def contracts_complete(self, player, contract_id):
        with self.lock:
            result = contracts.complete_contract(self.state, player, contract_id,
                                                 karma_module=karma,
                                                 responsibility_module=responsibility)
            if result.get("ok"):
                self.save()
            return result

    # -- ewolucja z samokrytycyzmem -------------------------------------------

    # -- Emergencja: zachowania świata z interakcji systemów ------------------

    def emergent_view(self):
        with self.lock:
            result = emergent.emergent_view(self.state)
            self.save()
            return result

    def emergent_evaluate(self, payload=None):
        with self.lock:
            payload = dict(payload or {})
            result = emergent.evaluate_emergent(
                self.state,
                apply_effects=payload.get("apply_effects", True) is not False,
                register=payload.get("register", True) is not False,
                contract=qbrain_contract(),
            )
            self.save()
            return result

    def emergent_forecast(self, horizon_generations=5):
        with self.lock:
            result = emergent.forecast_emergent(self.state, horizon_generations=horizon_generations)
            self.save()
            return result

    def evolve(self):
        with self.lock:
            report = self._evolve_locked()
            self.save()
            return {k: v for k, v in report.items() if not k.startswith("_")}

    def _score_variant(self, variant_index, rng):
        """Scoring wariantu — dokładnie UNeonWorldSubsystem::ScoreEvolutionVariant."""
        score = 0.0
        for species in self.state["species"]:
            score += species["fitness"]
            if species["fitness"] < 0.7 and variant_index == 2:
                score -= 2.0  # odważny wariant grozi wymarciem słabego gatunku
        if variant_index == 0:
            score -= 1.0  # stagnacja
        if variant_index == 1:
            score += 1.5  # równowaga rozwoju i bezpieczeństwa
        return round(score + rng.uniform(0.0, 0.25), 4)

    def _variant_risks(self, variant_index):
        """Ryzyka wariantu wykrywane w samokrytyce na podstawie bieżącego stanu."""
        species = self.state["species"]
        weak = [s for s in species if s["fitness"] < 0.7]
        leader = max(species, key=lambda s: s["fitness"]) if species else None
        dangerous = [r for r in self.state["regions"] if r["danger"] >= 7]
        risks = []
        if variant_index == 0:
            risks.append("stagnacja: niska presja selekcyjna (skala mutacji 0.04)")
            if leader and leader["fitness"] > 1.3:
                risks.append(
                    f"lider {leader['name']} (fitness {leader['fitness']:.2f}) "
                    f"może dalej uciekać pozostałym gatunkom")
            for s in weak:
                risks.append(
                    f"słaby gatunek {s['name']} (fitness {s['fitness']:.2f}) "
                    f"bez szansy na szybką poprawę")
        elif variant_index == 1:
            risks.append("umiarkowane ryzyko mutacji (skala mutacji 0.09)")
            for s in weak:
                risks.append(
                    f"słaby gatunek {s['name']} (fitness {s['fitness']:.2f}) "
                    f"wymaga obserwacji")
            if leader and leader["fitness"] > 1.3:
                risks.append(
                    f"przewaga lidera {leader['name']} (fitness {leader['fitness']:.2f}) "
                    f"utrzyma się bez hamulca")
        else:
            risks.append("destabilizacja: silne mutacje (skala mutacji 0.18)")
            for s in weak:
                risks.append(
                    f"ryzyko wymarcia słabego gatunku {s['name']} "
                    f"(fitness {s['fitness']:.2f} < 0.7)")
            if leader and leader["fitness"] > 1.3:
                risks.append(
                    f"ucieczka lidera {leader['name']} (fitness {leader['fitness']:.2f}) "
                    f"i marginalizacja reszty")
            for r in dangerous:
                risks.append(
                    f"region {r['region']} ma danger {r['danger']} — "
                    f"dalszy wzrost grozi destabilizacją")
        return risks

    def _apply_variant(self, variant_index, rng):
        """Zastosowanie wariantu — dokładnie UNeonWorldSubsystem::ApplyEvolutionVariant.

        Skale mutacji, hamulec lidera i strażnik niszy pochodzą z genomu
        rdzennego seeda METASeed (seed steruje parametrami ewolucji).
        """
        genome = metaseed_seeds.core_genome(self.state)
        seed_scales = [genome["mutation_scale_gentle"], genome["mutation_scale_balanced"],
                       genome["mutation_scale_bold"]]
        scale = seed_scales[variant_index]
        leader_brake = genome["leader_brake"]
        niche_bonus = genome["niche_guard_bonus"]
        species_changes = []
        leader = max(self.state["species"], key=lambda s: s["fitness"], default=None)
        leader_name = leader["name"] if leader else None
        leader_fitness = leader["fitness"] if leader else 0.0
        winter = datetime.now().month in (12, 1, 2)
        for species in self.state["species"]:
            before = species["fitness"]
            drift = rng.uniform(-scale, scale)
            # Zabezpieczenia Q-BRAIN 4D — identyczne jak w projekcji qbrain4d.py:
            # hamulec lidera, ochrona niszy słabego gatunku i limit kary zimowej.
            if leader_fitness > 1.3 and species["name"] == leader_name and drift > 0:
                drift *= leader_brake
            if before < 0.7:
                drift = max(drift, -0.01) + niche_bonus
            if winter and "wytrzymałość" in species.get("traits", []):
                drift = max(drift, -0.05)
            species["fitness"] = round(clamp(before + drift, FITNESS_MIN, FITNESS_MAX), 4)
            new_traits = []
            if species["fitness"] > 1.15 and rng.random() < 0.35:
                trait = TRAIT_POOL[rng.randint(0, len(TRAIT_POOL) - 1)]
                if trait not in species["traits"]:
                    species["traits"].append(trait)
                    new_traits.append(trait)
            species_changes.append({
                "name": species["name"],
                "fitness_before": before,
                "fitness_after": species["fitness"],
                "new_traits": new_traits,
            })

        # Nowy gatunek co 3 pokolenia (ochrona niszy: start z fitness 1.02).
        new_species = None
        generation = self.state["generation"]
        if generation % 3 == 0 and len(self.state["species"]) < MAX_SPECIES:
            name = NEW_SPECIES_POOL[rng.randint(0, len(NEW_SPECIES_POOL) - 1)]
            if all(s["name"] != name for s in self.state["species"]):
                new_species = {
                    "name": name,
                    "fitness": NEW_SPECIES_FITNESS,
                    "traits": [NEW_SPECIES_TRAIT],
                }
                self.state["species"].append(new_species)

        # Regiony zmieniają się ewolucyjnie, nie rewolucyjnie (±1, zakres 0..10).
        region_changes = []
        for region in self.state["regions"]:
            changes = {}
            for field in ("neon_level", "magic_level", "danger", "vegetation"):
                before = region[field]
                region[field] = clamp(before + rng.randint(-1, 1), 0, 10)
                if region[field] != before:
                    changes[field] = {"before": before, "after": region[field]}
            if changes:
                region_changes.append({"region": region["region"], "changes": changes})

        # NEON przesuwa aktywność sejsmiczną między regionami
        # (niezmiennik: zawsze tylko część regionów jest sejsmiczna).
        self._shift_seismic_activity(rng)
        return species_changes, new_species, region_changes

    def _algorithm_adjustment(self, generation):
        """Korekta algorytmu generowana z obserwacji świata po cyklu."""
        today = datetime.now().date()
        species = self.state["species"]
        leader = max(species, key=lambda s: s["fitness"]) if species else None
        weak = [s for s in species if s["fitness"] < 0.7]
        dangerous = [r for r in self.state["regions"] if r["danger"] >= 7]

        if leader and leader["fitness"] > 1.3:
            code = "leader_diminishing_returns"
            change = "ogranicz przyrost lidera"
            justification = (
                f"{leader['name']} osiągnął fitness {leader['fitness']:.2f} (> 1.30); "
                f"bez hamulca lidera jego przewaga rosłaby co pokolenie "
                f"i marginalizowała pozostałe gatunki.")
        elif weak:
            code = "niche_guard"
            change = "ochrona niszy słabego gatunku"
            names = ", ".join(f"{s['name']} ({s['fitness']:.2f})" for s in weak)
            justification = (
                f"Gatunki poniżej fitness 0.70: {names}. Strażnik niszy chroni "
                f"ich nisze przed przejęciem przez silniejsze gatunki, "
                f"zamiast wymuszać rewolucyjną mutację.")
        elif today.month in (12, 1, 2):
            code = "winter_penalty_cap"
            change = "kara zimowa maks -0.05 dla gatunków z wytrzymałością"
            hardy = [s["name"] for s in species if "wytrzymałość" in s.get("traits", [])]
            justification = (
                f"Sezon zimowy (miesiąc {today.month}): krótki dzień i mróz "
                f"zwiększają presję selekcyjną; limit kary chroni gatunki "
                f"z wytrzymałością ({', '.join(hardy) if hardy else 'brak w świecie'}) "
                f"przed kumulującą się marginalizacją.")
        elif dangerous:
            region = dangerous[0]
            code = "danger_softening"
            change = f"łagodzenie wzrostu zagrożenia w regionie {region['region']}"
            justification = (
                f"Region {region['region']} ma danger {region['danger']} (>= 7); "
                f"dalszy wzrost zagrożenia groziłby destabilizacją regionu, "
                f"więc NEON łagodzi jego dynamikę.")
        else:
            code = "night_event_weights_rotation"
            change = "rotacja wag wydarzeń nocnych"
            justification = (
                "Brak krytycznych obserwacji (brak uciekającego lidera, słabych "
                "gatunków i niebezpiecznych regionów); NEON rotuje wagi wydarzeń "
                "nocnych, by utrzymać presję ewolucyjną zgodną z czasem rzeczywistym.")
        return {
            "generation": generation,
            "date": today.isoformat(),
            "timestamp": now_iso(),
            "parameter": code,
            "change": change,
            "adjustment": f"{code}: {change}",
            "justification": justification,
        }

    def _evolve_locked(self):
        """Jeden cykl ewolucji z samokrytycyzmem (wywoływany pod blokadą)."""
        state = self.state
        # Algorithmic Responsibility: przed nowym cyklem ewaluuj decyzje,
        # których horyzont oceny dobiegł końca w bieżącym pokoleniu świata
        # (skutki mierzone na stanie tego pokolenia, przed kolejną ewolucją).
        responsibility_evaluations = responsibility.evaluate_due(state)
        responsibility_baseline = responsibility.baseline_snapshot(state)
        previous_generation = state["generation"]
        generation = previous_generation + 1

        # Deterministyczny seed jak w UE5: rok*10000 + miesiąc*100 + dzień + pokolenie*7919.
        now = datetime.now()
        seed = now.year * 10000 + now.month * 100 + now.day + generation * 7919

        # Q-BRAIN 4D: samokrytycyzm oparty o projekcję trajektorii w czasie,
        # a nie tylko o bieżący krok. Czas jest zmienną obliczeniową t:
        # NEON porównuje warianty na horyzoncie 5 pokoleń i odrzuca te,
        # których przyszła trajektoria przekracza próg bezpieczeństwa.
        qbrain_projection = qbrain4d.project_variants(
            state,
            generations=5,
            contract=qbrain_contract(),
            base_seed=seed,
            current_date=now.date(),
        )
        qbrain_by_index = {v["index"]: v for v in qbrain_projection["variants"]}
        legacy_rng = random.Random(seed + 999983)
        variants = []
        for index in range(3):
            legacy_score = self._score_variant(index, legacy_rng)
            projected = qbrain_by_index[index]
            risks = list(dict.fromkeys(projected["risks"] + self._variant_risks(index)))
            variants.append({
                "index": index,
                "name": VARIANT_NAMES[index],
                "score": projected["decision_score"],
                "legacy_one_step_score": legacy_score,
                "qbrain_decision_score": projected["decision_score"],
                "qbrain_max_risk": projected["max_risk"],
                "qbrain_terminal_risk": projected["terminal_risk"],
                "qbrain_min_fitness": projected["min_fitness"],
                "qbrain_avg_uncertainty": projected["avg_uncertainty"],
                "qbrain_rejected": projected["rejected"],
                "risks": risks,
            })
        best_index = qbrain_projection["recommended_variant"]["index"]
        best_score = qbrain_projection["recommended_variant"]["decision_score"]
        chosen_name = VARIANT_NAMES[best_index]
        reason = qbrain_projection["decision_reason"]
        self_critique = {
            "generation": generation,
            "date": now.date().isoformat(),
            "timestamp": now_iso(),
            "variants": variants,
            "chosen": chosen_name,
            "chosen_index": best_index,
            "reason": reason,
            "qbrain_projection": qbrain4d.projection_summary(qbrain_projection),
        }
        # Self-Critical Intelligence: decyzja ewolucyjna przechodzi pełny cykl
        # twierdzenie -> krytyka -> weryfikacja dowodów -> poprawka. NEON nie
        # wybiera wariantu na podstawie samego scoringu; twierdzenie o jego
        # optymalności musi przetrwać krytykę i projekcję Q-BRAIN.
        sci_decision = sci.evaluate_evolution_decision(
            state,
            qbrain_projection,
            variants,
            best_index,
            generation,
            contract=qbrain_contract(),
        )
        self_critique["sci"] = sci_decision
        self_critique["self_criticism_sentence"] = sci_decision["self_criticism_sentence"]

        state["generation"] = generation
        # Pierwszy krok projekcji Q-BRAIN i rzeczywiste zastosowanie wariantu
        # używają tego samego seeda oraz tych samych zabezpieczeń modelu.
        apply_rng = random.Random(seed + best_index * 100003)
        species_changes, new_species, region_changes = self._apply_variant(best_index, apply_rng)
        state["event"] = daily_event_for(now.date(), regions=state["regions"])
        # Karma wraca w czasie: powroty zaplanowane na to pokolenie aktywują efekty.
        karma_returns = karma.process_due_returns(state, responsibility_module=responsibility)
        if karma_returns:
            state["event"] = dict(state["event"])
            state["event"]["karma_returns"] = karma_returns
        # Migracje stworzeń zgodne z archipelagiem (morze/most/portal; kruki latają).
        state["migrations"] = archipelago.plan_migrations(
            state["species"], state["regions"],
            affinity_fn=lambda sp, rg: qbrain4d._species_region_affinity(sp, rg))
        contracts.refresh_contracts(state)
        self._refresh_portals()
        if state["event"].get("seismic"):
            # Wstrząs zmienia region: szczeliny runiczne (+magia), -roślinność.
            quake_region = state["event"]["region"]
            state["last_earthquake"] = dict(state["event"])
            self._apply_earthquake_to_region(quake_region, state["event"]["magnitude"])
            region_changes.append({
                "region": quake_region,
                "changes": {"earthquake": {"magnitude": state["event"]["magnitude"]}},
            })
        adjustment = self._algorithm_adjustment(generation)

        state["self_critique"] = self_critique
        state["self_critique_history"].append(self_critique)
        state["algorithm_adjustments"].append(adjustment)
        qbrain4d.record_projection_decision(
            state, qbrain_projection, best_index, generation, timestamp=self_critique["timestamp"])
        qbrain4d.record_snapshot(state, "evolution", contract=qbrain_contract())
        # Po zmianie świata SCI generuje świeże twierdzenia o regionach,
        # gatunkach i graczach; pozostają hipotezami do krytyki/weryfikacji.
        sci.generate_claims(state, contract=qbrain_contract(), limit=80)

        # Po zastosowaniu wariantu świat osiągnął nowe pokolenie: ewaluuj
        # decyzje, których horyzont oceny właśnie dobiegł końca (skutki
        # mierzone na stanie nowego pokolenia, przed rejestracją decyzji
        # bieżącego cyklu).
        due_now = responsibility.evaluate_due(state)
        if due_now.get("evaluated"):
            responsibility_evaluations = {
                "ok": True,
                "evaluated": (responsibility_evaluations.get("evaluated", []) + due_now["evaluated"]),
                "count": len(responsibility_evaluations.get("evaluated", [])) + len(due_now["evaluated"]),
            }

        # Algorithmic Responsibility: decyzje tego cyklu trafiają do księgi.
        # Decyzja ewolucyjna: przesłanki = projekcja Q-BRAIN + samokrytyka SCI;
        # skutki oczekiwane = pierwszy krok projekcji (delty fitness gatunków),
        # ewaluacja natychmiastowa mierzy trafność projekcji.
        chosen_projection = qbrain_by_index[best_index]
        first_point = (chosen_projection.get("points") or [{}])[0]
        evolution_effects = []
        for change in first_point.get("species_changes", []):
            evolution_effects.append({
                "metric": f"species_fitness:{change.get('name')}",
                "expected_delta": round(float(change.get("fitness_after", 0)) - float(change.get("fitness_before", 0)), 4),
                "tolerance": 0.15,
            })
        # Przesłanki SCI z rejestru twierdzeń: decyzja ewolucyjna opiera się
        # na twierdzeniach po krytyce i weryfikacji, a odrzucone warianty
        # trafiają do księgi jako poprawione twierdzenia z dowodami.
        sci_claims = []
        sci_claims_by_id = {c.get("id"): c for c in state.get("sci", {}).get("claims", [])}
        for sci_result in sci_decision.get("results", []):
            sci_claim = sci_claims_by_id.get(sci_result.get("claim_id"), {})
            corrected_claim = sci_claims_by_id.get(sci_claim.get("corrected_claim_id"), {})
            evidence_texts = [
                e.get("description") for e in sci_claim.get("evidence_for", []) + sci_claim.get("evidence_against", [])
            ][:4]
            sci_claims.append({
                "claim": corrected_claim.get("text") or sci_claim.get("text"),
                "original_claim": sci_claim.get("text"),
                "status": sci_claim.get("status"),
                "confidence": sci_claim.get("confidence"),
                "evidence": evidence_texts,
                "sci_claim_id": sci_claim.get("id"),
                "corrected_claim_id": sci_claim.get("corrected_claim_id"),
                "decision_use": sci_claim.get("decision_use"),
            })
        evolution_decision = responsibility.register_decision(
            state,
            "evolution",
            f"Ewolucja pokolenia {generation}: wariant {chosen_name}",
            reason,
            source="neon_autonomous",
            actor="NEON",
            premises={
                "sci_claims": sci_claims,
                "qbrain_projection": qbrain4d.projection_summary(qbrain_projection),
                "data_refs": [f"generation:{previous_generation}->{generation}", f"variant:{chosen_name}"],
            },
            expected_effects=evolution_effects,
            horizon_generations=0,
            baseline=responsibility_baseline,
        )
        responsibility.evaluate_decision(state, evolution_decision["id"])
        # Wydarzenie świata jako decyzja NEON-a (skutek: wydarzenie dnia).
        event_decision = responsibility.register_decision(
            state,
            "world_event",
            f"Wydarzenie świata: {state['event']['title']} ({state['event']['region']})",
            state["event"].get("description", ""),
            source="neon_autonomous",
            actor="NEON",
            premises={
                "sci_claims": [{
                    "claim": f"Wydarzenie „{state['event']['title']}” pasuje do stanu regionu "
                             f"{state['event']['region']} w pokoleniu {generation}.",
                    "status": "hypothesis",
                    "confidence": 0.6,
                    "evidence": [f"event_region={state['event']['region']}"],
                }],
                "data_refs": [f"event:{state['event']['title']}"],
            },
            expected_effects=[
                {"metric": "event_title:world", "expected_value": state["event"]["title"]},
                {"metric": "event_region:world", "expected_value": state["event"]["region"]},
            ],
            horizon_generations=0,
            baseline=responsibility_baseline,
        )
        responsibility.evaluate_decision(state, event_decision["id"])
        # Korekta algorytmu jako decyzja z horyzontem 1 pokolenia.
        correction_decision = responsibility.register_decision(
            state,
            "algorithm_correction",
            f"Korekta algorytmu: {adjustment['adjustment']}",
            adjustment["justification"],
            source="neon_autonomous",
            actor="NEON",
            premises={
                "sci_claims": [{
                    "claim": adjustment["justification"],
                    "status": "verified",
                    "confidence": 0.7,
                    "evidence": [f"parameter={adjustment['parameter']}"],
                }],
                "data_refs": [f"adjustment:{adjustment['parameter']}"],
            },
            expected_effects=[{
                # Skutek wykonawczy: korekta została zapisana w rejestrze korekt
                # (delta liczona do chwili rejestracji decyzji; SCI i inne
                # korekty cyklu mogą dopisać własne wpisy).
                "metric": "algorithm_adjustments_count:world",
                "expected_delta": len(state.get("algorithm_adjustments", []))
                - int(responsibility_baseline.get("algorithm_adjustments_count", 0)),
                "tolerance": 0,
            }],
            horizon_generations=0,
            baseline=responsibility_baseline,
        )
        responsibility.evaluate_decision(state, correction_decision["id"])
        responsibility_decisions = [evolution_decision["id"], event_decision["id"], correction_decision["id"]]
        if state["event"].get("seismic"):
            quake_decision = responsibility.register_decision(
                state,
                "earthquake",
                f"Wstrząs sejsmiczny: {state['event']['region']} "
                f"(magnituda {state['event'].get('magnitude')})",
                state["event"].get("description", ""),
                source="neon_autonomous",
                actor="NEON",
                premises={
                    "sci_claims": [{
                        "claim": f"Region {state['event']['region']} jest strefą sejsmiczną; wstrząs "
                                 f"otworzy runiczne szczeliny (+magia), uszkodzi roślinność i podniesie zagrożenie.",
                        "status": "verified",
                        "confidence": 0.85,
                        "evidence": [f"magnitude={state['event'].get('magnitude')}"],
                    }],
                    "data_refs": [f"region:{state['event']['region']}"],
                },
                expected_effects=[
                    {"metric": f"region_magic_level:{state['event']['region']}", "expected_delta": 1, "tolerance": 1.5},
                    {"metric": f"region_vegetation:{state['event']['region']}", "expected_delta": -1, "tolerance": 1.5},
                    {"metric": f"region_danger:{state['event']['region']}", "expected_delta": 1, "tolerance": 1.5},
                ],
                horizon_generations=1,
                baseline=responsibility_baseline,
            )
            responsibility_decisions.append(quake_decision["id"])

        # Emergencja: po zastosowaniu wariantu ewolucji interakcje systemów
        # (pogoda × gatunki × karma × sejsmika × gospodarka × plotka) mogą
        # wyłonić łańcuchy emergentne; NEON rejestruje je w księdze decyzji
        # i weryfikuje twierdzenia o nich przez SCI.
        emergent_report = emergent.evaluate_emergent(state, contract=qbrain_contract())
        responsibility_decisions.extend(emergent_report["decisions_registered"])

        # METASeedy: rdzenny seed NEON-a ewoluuje autonomicznie razem ze
        # światem — mutacja populacji, symulacja Q-BRAIN, weryfikacja SCI,
        # selekcja i uczenie na fitness świata (chyba że admin zamroził seed).
        seeds_report = metaseed_seeds.autonomous_step(
            state, qbrain_projection=qbrain_projection, contract=qbrain_contract())
        if seeds_report.get("decision_id"):
            responsibility_decisions.append(seeds_report["decision_id"])

        event = state["event"]
        neon_message = (
            f"Pokolenie {generation}. Wydarzenie: {event['title']} ({event['region']}). "
            f"Świat Meta Universum żyje i uczy się."
        )
        species_summary = ", ".join(
            f"{s['name']} {s['fitness']:.2f}" for s in state["species"])
        admin_text = (
            f"NEON — ewolucja świata: {neon_message} "
            f"Wybrany wariant: {chosen_name} (wynik Q-BRAIN {best_score:.2f}, "
            f"horyzont {qbrain_projection['horizon_generations']} pokoleń, "
            f"maks. ryzyko {qbrain_projection['recommended_variant']['max_risk']:.2f}). "
            f"Gatunki: {species_summary}. "
            + (f"Nowy gatunek: {new_species['name']} (fitness {new_species['fitness']:.2f}). "
               if new_species else "")
            + f"Korekta algorytmu: {adjustment['adjustment']}. "
            + (f"Powroty karmy: {', '.join(r['player'] + ' (' + r['effect'] + ')' for r in karma_returns)}. " if karma_returns else "")
            + (f"Emergencja: {', '.join(c['name_pl'] + ' (' + c['id'] + ', ' + format(c['intensity'], '.2f') + ')' for c in emergent_report['new_chains'])}. " if emergent_report["new_chains"] else "")
            + (f"Aktywne łańcuchy emergentne: {len(emergent_report['active_chains'])}. " if emergent_report["active_chains"] else "")
            + (f"METASeed: {seeds_report['selection']['winner_id']} wygrał selekcję i stał się rdzeniem {seeds_report['selection']['new_core_id']} (fitness świata {seeds_report['world_fitness_after']['total']:.3f}). "
               if seeds_report.get("selection", {}).get("winner_id")
               else (f"METASeed: rdzeń {seeds_report.get('core', {}).get('id', '')} utrzymany po selekcji populacji. "
                     if seeds_report.get("ok") else "METASeed: ewolucja seeda zamrożona. "))
            + (f"Migracje archipelagu: {', '.join(m['species'] + ' ' + str(m['from_island']) + '->' + str(m['to_island']) + ' (' + m['mode'] + ')' for m in state.get('migrations', []))}. " if state.get('migrations') else "")
            + sci_decision["self_criticism_sentence"]
        )
        admin_message = self._append_admin_message(state, "NEON", admin_text)

        note = (
            f"Pokolenie {generation}: wariant {chosen_name}; "
            + "; ".join(
                f"{c['name']}: fitness {c['fitness_before']:.2f} → {c['fitness_after']:.2f}"
                + (f"; zyskał cechę: {', '.join(c['new_traits'])}" if c["new_traits"] else "")
                for c in species_changes)
            + (f" | Nowy gatunek: {new_species['name']} (fitness {new_species['fitness']:.2f})"
               if new_species else "")
            + f" || Wydarzenie: {event['title']} ({event['region']}). "
            + f"Korekta algorytmu: {adjustment['adjustment']}."
        )
        state["log"].append({
            "generation": generation,
            "date": now.date().isoformat(),
            "timestamp": now_iso(),
            "chosen_variant": chosen_name,
            "event": event["title"],
            "region": event["region"],
            "note": note,
        })
        state["log"] = state["log"][-LOG_MAX_ENTRIES:]

        return {
            "ok": True,
            "generation": generation,
            "previous_generation": previous_generation,
            "chosen_variant": {"index": best_index, "name": chosen_name, "score": best_score},
            "variants": variants,
            "species": [
                {"name": s["name"], "fitness": s["fitness"], "traits": list(s["traits"])}
                for s in state["species"]
            ],
            "species_changes": species_changes,
            "migrations": [dict(m) for m in state.get("migrations", [])],
            "karma_returns": karma_returns,
            "emergent": {
                "new_chains": emergent_report["new_chains"],
                "active_chains": emergent_report["active_chains"],
                "expired_chains": emergent_report["expired_chains"],
                "decisions_registered": emergent_report["decisions_registered"],
                "sci_claims": emergent_report["sci_claims"],
                "economy": emergent_report["economy"],
            },
            "karma": karma.karma_summary(state),
            "contracts": contracts.contracts_summary(state),
            "metaseed_seeds": {
                "core": seeds_report.get("core"),
                "selection": seeds_report.get("selection"),
                "world_fitness": seeds_report.get("world_fitness_after"),
                "learning_nudges": seeds_report.get("learning_nudges", []),
                "decision_id": seeds_report.get("decision_id"),
                "frozen": seeds_report.get("skipped") == "frozen",
            },
            "new_species": new_species,
            "regions": [dict(r) for r in state["regions"]],
            "region_changes": region_changes,
            "event": dict(event),
            "algorithm_adjustment": adjustment,
            "self_critique": self_critique,
            "sci": sci_decision,
            "self_criticism_sentence": sci_decision["self_criticism_sentence"],
            "qbrain_projection": qbrain4d.projection_summary(qbrain_projection),
            "neon_message": neon_message,
            "seismic_regions": [r["region"] for r in seismic_regions_of(state["regions"])],
            "last_earthquake": state.get("last_earthquake"),
            "portals": [dict(p) for p in state.get("portals", [])],
            "responsibility": {
                "decisions_registered": responsibility_decisions,
                "evaluated_before_cycle": [d["id"] for d in responsibility_evaluations.get("evaluated", [])],
                "audit": responsibility.audit_view(state)["audit"],
            },
            "timestamp": now_iso(),
            "_admin_message": admin_message,
        }


# ---------------------------------------------------------------------------
# Warstwa HTTP (tylko http.server z biblioteki standardowej)
# ---------------------------------------------------------------------------

class NeonRequestHandler(BaseHTTPRequestHandler):
    """Obsługa endpointów NEON Core. Odpowiedzi zawsze JSON (UTF-8)."""

    server_version = "NeonCore/1.0"
    protocol_version = "HTTP/1.1"

    # -- narzędzia odpowiedzi ----------------------------------------------

    def _send_json(self, status, payload):
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def _send_error_json(self, status, message, extra=None):
        payload = {"ok": False, "error": message}
        if extra:
            payload.update(extra)
        self._send_json(status, payload)

    def log_message(self, fmt, *args):
        # Logowanie na stdout (zamiast domyślnego stderr).
        print(f"[{now_iso()}] {self.address_string()} - {fmt % args}", flush=True)

    def _read_json_body(self):
        """Czyta i parsuje ciało JSON; przy błędzie wysyła 400 i zwraca None."""
        length_header = self.headers.get("Content-Length")
        try:
            length = int(length_header) if length_header else 0
        except ValueError:
            length = 0
        if length <= 0:
            self._send_error_json(400, "Brak ciała żądania (oczekiwano JSON).")
            return None
        raw = self.rfile.read(length)
        try:
            payload = json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            self._send_error_json(400, f"Nieprawidłowy JSON: {exc}")
            return None
        if not isinstance(payload, dict):
            self._send_error_json(400, "Ciało żądania musi być obiektem JSON.")
            return None
        return payload

    # -- routing -------------------------------------------------------------

    def do_OPTIONS(self):
        # Obsługa preflight CORS (przydatna przy testach z przeglądarki).
        self.send_response(204)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path.rstrip("/") or "/"
        query = parse_qs(parsed.query)
        core = self.server.neon_core
        if path == "/health":
            self._send_json(200, core.health())
        elif path == "/world-state":
            self._send_json(200, core.world_state_view())
        elif path == "/qbrain/timeline":
            self._send_json(200, core.qbrain_timeline(limit=_query_int(query, "limit", 80)))
        elif path == "/qbrain/forecast":
            self._send_json(200, core.qbrain_forecast(
                horizon_generations=_query_int(query, "horizon_generations", _query_int(query, "generations", 5)),
                horizon_days=_query_int(query, "horizon_days", _query_int(query, "days", 7)),
            ))
        elif path == "/reputation":
            self._handle_reputation(core, query)
        elif path == "/karma":
            self._handle_karma(core, query)
        elif path == "/contracts":
            self._handle_contracts(core, query)
        elif path == "/emergent":
            self._send_json(200, core.emergent_view())
        elif path == "/emergent/forecast":
            horizon = _query_int(query, "horizon", 5)
            self._send_json(200, core.emergent_forecast(horizon_generations=horizon))
        elif path == "/archipelago":
            self._send_json(200, core.archipelago_view())
        elif path == "/qpy/program":
            self._send_json(200, core.qpy_program())
        elif path == "/qpy/conflicts":
            self._send_json(200, core.qpy_conflicts())
        elif path == "/sci/claims":
            status_values = query.get("status") or []
            kind_values = query.get("kind") or []
            self._send_json(200, core.sci_claims(
                status=status_values[0] if status_values else None,
                kind=kind_values[0] if kind_values else None,
                limit=_query_int(query, "limit", 80),
            ))
        elif path == "/sci/errors":
            self._send_json(200, core.sci_errors(limit=_query_int(query, "limit", 80)))
        elif path == "/sci/status":
            self._send_json(200, core.sci_status())
        elif path == "/metaseed/state":
            self._send_json(200, core.metaseed_state())
        elif path == "/metaseed/memory":
            self._send_json(200, core.metaseed_memory(limit=_query_int(query, "limit", 40)))
        elif path == "/metaseed/plan":
            self._send_json(200, core.metaseed_plan())
        elif path == "/metaseed/seeds":
            self._send_json(200, core.metaseed_seeds_view())
        elif path == "/responsibility/decisions":
            status_values = query.get("status") or []
            type_values = query.get("type") or []
            self._send_json(200, core.responsibility_decisions(
                limit=_query_int(query, "limit", 50),
                status=status_values[0] if status_values else None,
                decision_type=type_values[0] if type_values else None,
            ))
        elif path == "/responsibility/decision":
            id_values = query.get("id") or []
            decision_id = id_values[0].strip() if id_values else ""
            if not decision_id:
                self._send_error_json(
                    400, "Brak identyfikatora decyzji (parametr 'id', np. /responsibility/decision?id=DEC-000001).")
                return
            result = core.responsibility_decision(decision_id)
            self._send_json(200 if result.get("ok") else 404, result)
        elif path == "/responsibility/errors":
            self._send_json(200, core.responsibility_errors())
        elif path == "/responsibility/audit":
            self._send_json(200, core.responsibility_audit())
        elif path == "/admin/messages":
            self._send_json(200, core.admin_messages())
        elif path == "/":
            self._send_json(200, {
                "ok": True,
                "service": "neon-core",
                "generation": core.health()["generation"],
                "endpoints": [
                    "GET /health",
                    "GET /world-state",
                    "POST /deed",
                    "POST /witness",
                    "GET /reputation",
                    "GET /karma?player=",
                    "GET /contracts?player=",
                    "POST /contracts/accept",
                    "POST /contracts/complete",
                    "GET /archipelago",
                    "POST /earthquake",
                    "POST /evolve",
                    "GET /qbrain/timeline",
                    "POST /qbrain/project",
                    "GET /qbrain/forecast",
                    "POST /qbrain/simulate-deed",
                    "GET /qpy/program",
                    "POST /qpy/evaluate",
                    "POST /qpy/node",
                    "POST /qpy/edge",
                    "GET /qpy/conflicts",
                    "GET /sci/claims",
                    "POST /sci/claim",
                    "POST /sci/critique",
                    "POST /sci/verify",
                    "POST /sci/cycle",
                    "GET /sci/errors",
                    "GET /sci/status",
                    "GET /metaseed/state",
                    "POST /metaseed/cycle",
                    "GET /metaseed/memory",
                    "GET /metaseed/plan",
                    "GET /metaseed/seeds",
                    "POST /metaseed/seeds/evolve",
                    "POST /metaseed/seeds/rollback",
                    "POST /metaseed/seeds/freeze",
                    "GET /responsibility/decisions",
                    "GET /responsibility/decision",
                    "POST /responsibility/decision",
                    "POST /responsibility/evaluate",
                    "GET /responsibility/errors",
                    "GET /responsibility/audit",
                    "GET /admin/messages",
                    "POST /admin/messages",
                ],
            })
        elif path in ("/deed", "/witness", "/evolve", "/earthquake", "/qbrain/project", "/qbrain/simulate-deed", "/qpy/evaluate", "/qpy/node", "/qpy/edge", "/sci/claim", "/sci/critique", "/sci/verify", "/sci/cycle", "/metaseed/cycle", "/metaseed/seeds/evolve", "/metaseed/seeds/rollback", "/metaseed/seeds/freeze", "/responsibility/decision", "/responsibility/evaluate", "/contracts/accept", "/contracts/complete"):
            self._send_error_json(405, f"Metoda GET niedozwolona dla {path}; użyj POST.")
        else:
            self._send_error_json(404, f"Nieznana ścieżka: {path}")

    def do_POST(self):
        path = urlparse(self.path).path.rstrip("/") or "/"
        core = self.server.neon_core
        if path == "/deed":
            self._handle_deed(core)
        elif path == "/witness":
            self._handle_witness(core)
        elif path == "/earthquake":
            self._handle_earthquake(core)
        elif path == "/evolve":
            self._handle_evolve(core)
        elif path == "/qbrain/project":
            self._handle_qbrain_project(core)
        elif path == "/qbrain/simulate-deed":
            self._handle_qbrain_simulate_deed(core)
        elif path == "/qpy/evaluate":
            self._handle_qpy_evaluate(core)
        elif path == "/qpy/node":
            self._handle_qpy_node(core)
        elif path == "/qpy/edge":
            self._handle_qpy_edge(core)
        elif path == "/sci/claim":
            self._handle_sci_claim(core)
        elif path == "/sci/critique":
            self._handle_sci_critique(core)
        elif path == "/sci/verify":
            self._handle_sci_verify(core)
        elif path == "/sci/cycle":
            self._handle_sci_cycle(core)
        elif path == "/metaseed/cycle":
            self._handle_metaseed_cycle(core)
        elif path == "/metaseed/seeds/evolve":
            self._handle_metaseed_seeds_evolve(core)
        elif path == "/metaseed/seeds/rollback":
            self._handle_metaseed_seeds_rollback(core)
        elif path == "/metaseed/seeds/freeze":
            self._handle_metaseed_seeds_freeze(core)
        elif path == "/responsibility/decision":
            self._handle_responsibility_decision(core)
        elif path == "/responsibility/evaluate":
            self._handle_responsibility_evaluate(core)
        elif path == "/emergent/evaluate":
            self._handle_emergent_evaluate(core)
        elif path == "/contracts/accept":
            self._handle_contracts_accept(core)
        elif path == "/contracts/complete":
            self._handle_contracts_complete(core)
        elif path == "/admin/messages":
            self._handle_admin_message(core)
        elif path in ("/health", "/world-state", "/reputation", "/karma", "/contracts", "/archipelago", "/emergent", "/emergent/forecast", "/qbrain/timeline", "/qbrain/forecast", "/qpy/program", "/qpy/conflicts", "/sci/claims", "/sci/errors", "/sci/status", "/metaseed/state", "/metaseed/memory", "/metaseed/plan", "/metaseed/seeds", "/responsibility/decisions", "/responsibility/decision", "/responsibility/errors", "/responsibility/audit"):
            self._send_error_json(405, f"Metoda POST niedozwolona dla {path}; użyj GET.")
        else:
            self._send_error_json(404, f"Nieznana ścieżka: {path}")

    # -- endpointy -------------------------------------------------------------

    def _handle_karma(self, core, query):
        player_values = query.get("player") or []
        player = player_values[0].strip() if player_values else ""
        if not player:
            self._send_error_json(400, "Brak gracza (parametr 'player', np. /karma?player=Marcus).")
            return
        self._send_json(200, core.karma_view(player))

    def _handle_contracts(self, core, query):
        player_values = query.get("player") or []
        player = player_values[0].strip() if player_values else None
        self._send_json(200, core.contracts_view(player=player or None))

    def _handle_emergent_evaluate(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        result = core.emergent_evaluate(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_contracts_accept(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        player = str(payload.get("player") or "").strip()
        contract_id = str(payload.get("contract_id") or payload.get("id") or "").strip()
        if not player or not contract_id:
            self._send_error_json(400, "Wymagane pola: 'player' i 'contract_id'.")
            return
        result = core.contracts_accept(player, contract_id)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_contracts_complete(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        player = str(payload.get("player") or "").strip()
        contract_id = str(payload.get("contract_id") or payload.get("id") or "").strip()
        if not player or not contract_id:
            self._send_error_json(400, "Wymagane pola: 'player' i 'contract_id'.")
            return
        result = core.contracts_complete(player, contract_id)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_responsibility_decision(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        result = core.responsibility_register(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_responsibility_evaluate(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        raw_id = payload.get("id", payload.get("decision_id"))
        decision_id = str(raw_id).strip() if raw_id is not None else None
        result = core.responsibility_evaluate(decision_id or None)
        self._send_json(200 if result.get("ok") else 404, result)

    def _handle_metaseed_cycle(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        result = core.metaseed_cycle(payload)
        if not result.get("ok"):
            self._send_error_json(400, result.get("error", "Błąd cyklu METASeed."))
            return
        self._send_json(200, result)

    def _handle_metaseed_seeds_evolve(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        result = core.metaseed_seeds_evolve(payload)
        if not result.get("ok"):
            self._send_error_json(409 if result.get("frozen") else 400,
                                  result.get("error", "Błąd ewolucji METASeedów."))
            return
        self._send_json(200, result)

    def _handle_metaseed_seeds_rollback(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        result = core.metaseed_seeds_rollback(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_metaseed_seeds_freeze(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        result = core.metaseed_seeds_freeze(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_deed(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        raw_deed = payload.get("deed", payload.get("deed_type", payload.get("type")))
        deed = normalize_deed(raw_deed)
        if deed is None:
            self._send_error_json(
                400,
                "Brak lub nieznany czyn (pole 'deed').",
                {"known_deeds": sorted(DEED_WEIGHTS)},
            )
            return
        raw_player = payload.get("player", payload.get("player_name", payload.get("name")))
        player = str(raw_player).strip() if raw_player is not None else ""
        if not player:
            player = "unknown"
        raw_region = payload.get("region")
        region = normalize_region(raw_region)
        if region is None and raw_region is not None:
            region = str(raw_region)  # nieznany region zapisujemy dosłownie w historii
        client_morality = payload.get("morality")
        if not isinstance(client_morality, (int, float)) or isinstance(client_morality, bool):
            client_morality = None
        witnesses, witnesses_error = parse_witnesses(payload.get("witnesses"), region)
        if witnesses_error is not None:
            self._send_error_json(400, witnesses_error, {"known_regions": REGION_ORDER})
            return
        result = core.register_deed(
            player=player,
            deed=deed,
            region=region,
            client_morality=client_morality,
            client_timestamp=payload.get("timestamp"),
            witnesses=witnesses,
            target_id=payload.get("target_id", payload.get("target")),
            target_kind=payload.get("target_kind"),
            self_defense=bool(payload.get("self_defense", False)),
            silent=bool(payload.get("silent", False)),
            captured_alive=bool(payload.get("captured_alive", False)),
            method=payload.get("method"),
        )
        self._send_json(200, result)

    def _handle_witness(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        raw_player = payload.get("player", payload.get("player_name", payload.get("name")))
        player = str(raw_player).strip() if raw_player is not None else ""
        if not player:
            self._send_error_json(400, "Brak gracza (pole 'player').")
            return
        raw_deed = payload.get("deed", payload.get("deed_type", payload.get("type")))
        deed = normalize_deed(raw_deed)
        if deed is None:
            self._send_error_json(
                400,
                "Brak lub nieznany czyn (pole 'deed').",
                {"known_deeds": sorted(DEED_WEIGHTS)},
            )
            return
        region = normalize_region(payload.get("region"))
        if region is None:
            self._send_error_json(400, "Brak lub nieznany region (pole 'region').",
                                  {"known_regions": REGION_ORDER})
            return
        personal = payload.get("personal", True)
        if not isinstance(personal, bool):
            self._send_error_json(400, "Pole 'personal' musi być wartością logiczną (true/false).")
            return
        strength = payload.get("strength", 1.0)
        if isinstance(strength, bool) or not isinstance(strength, (int, float)) \
                or not (0.0 <= float(strength) <= 1.0):
            self._send_error_json(400, "Siła świadka musi być liczbą 0..1 (pole 'strength').")
            return
        timestamp = payload.get("timestamp")
        if timestamp is not None:
            try:
                reputation.to_unix_seconds(timestamp)
            except ValueError:
                self._send_error_json(
                    400,
                    "Nieparsowalny znacznik czasu (pole 'timestamp'; sekundy unix albo ISO 8601).")
                return
        witness_id = payload.get("witness_id", payload.get("id"))
        witness_name = payload.get("witness_name")
        result = core.register_witness(
            player=player,
            deed=deed,
            region=region,
            witness_id=str(witness_id) if witness_id is not None else None,
            witness_name=str(witness_name) if witness_name is not None else None,
            personal=personal,
            strength=float(strength),
            timestamp=timestamp,
        )
        self._send_json(200, result)

    def _handle_reputation(self, core, query):
        players = query.get("player") or []
        player = players[0].strip() if players else ""
        if not player:
            self._send_error_json(
                400,
                "Brak gracza (parametr 'player', np. /reputation?player=Marcus).")
            return
        region = None
        regions = query.get("region") or []
        if regions:
            region = normalize_region(regions[0])
            if region is None:
                self._send_error_json(400, "Nieznany region (parametr 'region').",
                                      {"known_regions": REGION_ORDER})
                return
        now = None
        nows = query.get("now") or []
        if nows:
            now = nows[0]
            try:
                reputation.to_unix_seconds(now)
            except ValueError:
                self._send_error_json(
                    400,
                    "Nieparsowalny czas (parametr 'now'; sekundy unix albo ISO 8601).")
                return
        self._send_json(200, core.reputation_view(player, region=region, now=now))

    def _handle_earthquake(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        region = normalize_region(payload.get("region"))
        if region is None:
            self._send_error_json(400, "Brak lub nieznany region (pole 'region').",
                                  {"known_regions": REGION_ORDER})
            return
        magnitude = payload.get("magnitude", 5.0)
        if not isinstance(magnitude, (int, float)) or isinstance(magnitude, bool):
            self._send_error_json(400, "Magnituda musi być liczbą 1-9 (pole 'magnitude').")
            return
        result = core.register_earthquake(
            region, magnitude, payload.get("timestamp"),
            source=str(payload.get("source") or "game_report"))
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_evolve(self, core):
        # Ciało żądania jest opcjonalne; jeśli występuje, musi być poprawnym JSON.
        length_header = self.headers.get("Content-Length")
        try:
            length = int(length_header) if length_header else 0
        except ValueError:
            length = 0
        if length > 0:
            raw = self.rfile.read(length)
            try:
                json.loads(raw.decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                self._send_error_json(400, f"Nieprawidłowy JSON: {exc}")
                return
        self._send_json(200, core.evolve())

    def _read_optional_json_body(self):
        """Czyta opcjonalne ciało JSON; brak ciała oznacza pusty obiekt."""
        length_header = self.headers.get("Content-Length")
        try:
            length = int(length_header) if length_header else 0
        except ValueError:
            length = 0
        if length <= 0:
            return {}
        raw = self.rfile.read(length)
        try:
            payload = json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            self._send_error_json(400, f"Nieprawidłowy JSON: {exc}")
            return None
        if not isinstance(payload, dict):
            self._send_error_json(400, "Ciało żądania musi być obiektem JSON.")
            return None
        return payload

    def _handle_qbrain_project(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        generations = payload.get("generations", payload.get("horizon_generations", 5))
        if not isinstance(generations, int) or isinstance(generations, bool):
            self._send_error_json(400, "Liczba pokoleń musi być liczbą całkowitą 1-25 (pole 'generations').")
            return
        variants = payload.get("variants", payload.get("variant_indices"))
        if variants is not None and not isinstance(variants, list):
            self._send_error_json(400, "Warianty muszą być listą indeksów 0-2 (pole 'variants').")
            return
        self._send_json(200, core.qbrain_project(generations=generations, variant_indices=variants))

    def _handle_qbrain_simulate_deed(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        raw_deed = payload.get("deed", payload.get("deed_type", payload.get("type")))
        deed = normalize_deed(raw_deed)
        if deed is None:
            self._send_error_json(
                400,
                "Brak lub nieznany czyn (pole 'deed').",
                {"known_deeds": sorted(DEED_WEIGHTS)},
            )
            return
        raw_player = payload.get("player", payload.get("player_name", payload.get("name")))
        player = str(raw_player).strip() if raw_player is not None else ""
        if not player:
            player = "unknown"
        raw_region = payload.get("region")
        region = normalize_region(raw_region)
        if raw_region is not None and region is None:
            self._send_error_json(400, "Nieznany region (pole 'region').", {"known_regions": REGION_ORDER})
            return
        generations = payload.get("generations", payload.get("horizon_generations", 5))
        if not isinstance(generations, int) or isinstance(generations, bool):
            self._send_error_json(400, "Liczba pokoleń musi być liczbą całkowitą 1-25 (pole 'generations').")
            return
        current_morality = payload.get("morality", payload.get("current_morality"))
        if current_morality is not None and (
                not isinstance(current_morality, (int, float)) or isinstance(current_morality, bool)):
            self._send_error_json(400, "Moralność musi być liczbą (pole 'morality').")
            return
        self._send_json(200, core.qbrain_simulate_deed(
            player=player,
            deed=deed,
            region=region,
            generations=generations,
            current_morality=current_morality,
        ))

    def _handle_qpy_evaluate(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        raw_region = payload.get("region")
        if raw_region is not None:
            region = normalize_region(raw_region)
            if region is None:
                self._send_error_json(400, "Nieznany region (pole 'region').", {"known_regions": REGION_ORDER})
                return
            payload["region"] = region
        position = payload.get("position") or payload.get("location")
        if position is not None and not isinstance(position, dict):
            self._send_error_json(400, "Pozycja musi być obiektem {x,y,z} w metrach (pole 'position').")
            return
        self._send_json(200, core.qpy_evaluate(payload))

    def _handle_qpy_node(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        raw_region = payload.get("region")
        if raw_region is not None:
            region = normalize_region(raw_region)
            if region is None:
                self._send_error_json(400, "Nieznany region (pole 'region').", {"known_regions": REGION_ORDER})
                return
            payload["region"] = region
        result = core.qpy_add_node(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_qpy_edge(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        result = core.qpy_add_edge(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _prepare_sci_payload(self, payload):
        raw_region = payload.get("region")
        if raw_region is not None:
            region = normalize_region(raw_region)
            if region is None:
                self._send_error_json(400, "Nieznany region (pole 'region').", {"known_regions": REGION_ORDER})
                return None
            payload["region"] = region
        return payload

    def _handle_sci_claim(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        payload = self._prepare_sci_payload(payload)
        if payload is None:
            return
        result = core.sci_add_claim(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_sci_critique(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        payload = self._prepare_sci_payload(payload)
        if payload is None:
            return
        if not (payload.get("claim_id") or payload.get("id") or payload.get("text") or payload.get("claim")):
            self._send_error_json(400, "Brak claim_id albo treści twierdzenia (pole 'claim_id'/'text').")
            return
        result = core.sci_critique(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_sci_verify(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        payload = self._prepare_sci_payload(payload)
        if payload is None:
            return
        if not (payload.get("claim_id") or payload.get("id") or payload.get("text") or payload.get("claim")):
            self._send_error_json(400, "Brak claim_id albo treści twierdzenia (pole 'claim_id'/'text').")
            return
        result = core.sci_verify(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_sci_cycle(self, core):
        payload = self._read_optional_json_body()
        if payload is None:
            return
        payload = self._prepare_sci_payload(payload)
        if payload is None:
            return
        if not (payload.get("claim_id") or payload.get("id") or payload.get("text") or payload.get("claim")):
            self._send_error_json(400, "Brak claim_id albo treści twierdzenia (pole 'claim_id'/'text').")
            return
        result = core.sci_cycle(payload)
        self._send_json(200 if result.get("ok") else 400, result)

    def _handle_admin_message(self, core):
        payload = self._read_json_body()
        if payload is None:
            return
        raw_text = payload.get("text", payload.get("message"))
        text = str(raw_text).strip() if raw_text is not None else ""
        if not text:
            self._send_error_json(400, "Brak treści wiadomości (pole 'text').")
            return
        raw_from = payload.get("from", payload.get("sender", payload.get("author")))
        sender = str(raw_from).strip() if raw_from is not None else ""
        if not sender:
            sender = "Marcus"
        self._send_json(200, core.post_admin_message(sender, text))


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="NEON Core Server — zewnętrzny rdzeń NEON-a (świat gry Last Neon).")
    parser.add_argument("--port", type=int, default=8777,
                        help="Port serwera (domyślnie 8777).")
    parser.add_argument("--host", default="127.0.0.1",
                        help="Adres nasłuchu (domyślnie 127.0.0.1; "
                             "użyj 0.0.0.0, by udostępnić w sieci lokalnej).")
    parser.add_argument("--seed", default=None,
                        help="Ścieżka do źródłowego stanu NEON-a (world-state.json) "
                             "używanego przy pierwszym starcie.")
    args = parser.parse_args(argv)

    core = NeonCore(state_path=STATE_PATH, seed_path=args.seed)
    server = ThreadingHTTPServer((args.host, args.port), NeonRequestHandler)
    server.neon_core = core
    server.daemon_threads = True

    print("=" * 64, flush=True)
    print("NEON CORE SERVER — rdzeń NEON-a, boga świata Last Neon", flush=True)
    print(f"Nasłuch: http://{args.host}:{args.port}", flush=True)
    print(f"Stan świata: {STATE_PATH} (pokolenie {core.health()['generation']})", flush=True)
    print("Endpointy: GET /health, GET /world-state, POST /deed, POST /witness, GET /reputation,", flush=True)
    print("           GET /karma, GET /contracts, POST /contracts/accept, POST /contracts/complete, GET /archipelago,", flush=True)
    print("           POST /earthquake, POST /evolve,", flush=True)
    print("           GET /qbrain/timeline, POST /qbrain/project, GET /qbrain/forecast,", flush=True)
    print("           POST /qbrain/simulate-deed, GET /qpy/program, POST /qpy/evaluate,", flush=True)
    print("           POST /qpy/node, POST /qpy/edge, GET /qpy/conflicts,", flush=True)
    print("           GET /sci/claims, POST /sci/claim, POST /sci/critique, POST /sci/verify,", flush=True)
    print("           POST /sci/cycle, GET /sci/errors, GET /sci/status,", flush=True)
    print("           GET /responsibility/decisions, GET /responsibility/audit,", flush=True)
    print("           POST /responsibility/evaluate, GET /responsibility/errors,", flush=True)
    print("           GET /admin/messages, POST /admin/messages", flush=True)
    print("Zatrzymanie: Ctrl+C", flush=True)
    print("=" * 64, flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[NEON] Zatrzymywanie serwera...", flush=True)
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
