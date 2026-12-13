#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
NEON CORE SERVER — zewnętrzny rdzeń NEON-a, boga świata gry Last Neon.

Serwer jest osobny od kodu gry (UE5). Gra (UNeonWorldSubsystem) wysyła do
niego czyny graczy i pobiera stan świata, a rdzeń:
  - utrzymuje moralność i ścieżkę losu każdego gracza (Pure/Neutral/Guilty),
  - prowadzi ewolucję świata z samokrytycyzmem (3 warianty, scoring, ryzyka),
  - generuje wydarzenie dnia i korekty algorytmu z obserwacji świata,
  - prowadzi czat admina (Marcus <-> NEON),
  - zarządza sejsmiką: trzęsienia tylko w regionach sejsmicznych
    (seismic_activity > 0); NEON przesuwa aktywność między regionami,
    ale zawsze tylko mniejszość regionów jest sejsmiczna, a Bielsko-Biała
    i Wrocław są zawsze bezpieczne (decyzja admina Marcusa),
  - zarządza portalami NEON-a: rzadka, magiczna alternatywa dla dróg
    ciągłego świata; NEON zamyka portale przy wydarzeniach świata
    (trzęsienie, burza neonowa w regionie trasy).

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
from urllib.parse import urlparse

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
DEFAULT_SEISMIC = {r["region"]: r["seismic_activity"] for r in DEFAULT_REGIONS}
# Niezmiennik świata: zawsze tylko mniejszość regionów jest sejsmiczna
# (maks. 1/3 regionów, co najmniej 1 strefa). Bielsko-Biała i Wrocław są
# ZAWSZE bezpieczne sejsmicznie (decyzja admina Marcusa) — NEON nigdy
# nie budzi tam sejsmiki.
SEISMIC_REGIONS_MIN = 1
ALWAYS_SEISMIC_SAFE = {"BielskoBiala", "Wroclaw"}


def seismic_regions_max(region_count):
    return max(1, region_count // 3)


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
            if "status" in lowered or "raport" in lowered:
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
                f"- {r['region']} ({display}): neon {r['neon_level']}, "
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
        """NEON zamyka portale przy wydarzeniach świata w regionach trasy."""
        event = self.state.get("event") or {}
        for portal in self.state.get("portals", []):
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

    def register_earthquake(self, region, magnitude, client_timestamp=None):
        """Rejestruje trzęsienie z gry/admina. Epicentrum tylko w regionie sejsmicznym."""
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
            message = self._append_admin_message(
                self.state, "NEON",
                f"Wstrząs sejsmiczny: {region} ({display}), magnituda {magnitude:.1f}. "
                f"Runiczne szczeliny podniosły magię regionu; roślinność ucierpiała. "
                f"Regiony bezpieczne pozostają spokojne.")
            self.save()
            return {
                "ok": True,
                "event": event,
                "region_state": changed_region,
                "seismic_regions": [r["region"] for r in seismic_regions_of(self.state["regions"])],
                "neon_message": message["text"],
            }

    # -- czyny graczy ---------------------------------------------------------

    def register_deed(self, player, deed, region=None, client_morality=None,
                      client_timestamp=None):
        """Rejestruje czyn gracza: waga z FateComponent, moralność -100..100, historia."""
        with self.lock:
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
            self.state["deed_history"].append({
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
            })
            self.state["deed_history"] = self.state["deed_history"][-DEED_HISTORY_MAX:]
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
            }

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
            }

    def health(self):
        with self.lock:
            return {"ok": True, "service": "neon-core",
                    "generation": self.state["generation"]}

    # -- ewolucja z samokrytycyzmem -------------------------------------------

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
        """Zastosowanie wariantu — dokładnie UNeonWorldSubsystem::ApplyEvolutionVariant."""
        scale = VARIANT_MUTATION_SCALES[variant_index]
        species_changes = []
        for species in self.state["species"]:
            before = species["fitness"]
            drift = rng.uniform(-scale, scale)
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
        previous_generation = state["generation"]
        state["generation"] += 1
        generation = state["generation"]

        # Deterministyczny seed jak w UE5: rok*10000 + miesiąc*100 + dzień + pokolenie*7919.
        now = datetime.now()
        seed = now.year * 10000 + now.month * 100 + now.day + generation * 7919
        rng = random.Random(seed)

        # Samokrytycyzm: wygeneruj 3 warianty, oceń ryzyka, wybierz najlepszy.
        variants = []
        best_index, best_score = 1, None
        for index in range(3):
            score = self._score_variant(index, rng)
            variants.append({
                "index": index,
                "name": VARIANT_NAMES[index],
                "score": score,
                "risks": self._variant_risks(index),
            })
            if best_score is None or score > best_score:
                best_index, best_score = index, score
        chosen_name = VARIANT_NAMES[best_index]
        runner_up = max((v for v in variants if v["index"] != best_index),
                        key=lambda v: v["score"], default=None)
        reason = (
            f"Wariant {chosen_name} uzyskał najwyższy wynik ({best_score:.2f})"
            + (f", wyższy od wariantu {runner_up['name']} ({runner_up['score']:.2f})"
               if runner_up else "")
            + " — najlepszy bilans rozwoju i bezpieczeństwa; pozostałe warianty "
              "odrzucono ze względu na wykryte ryzyka."
        )
        self_critique = {
            "generation": generation,
            "date": now.date().isoformat(),
            "timestamp": now_iso(),
            "variants": variants,
            "chosen": chosen_name,
            "chosen_index": best_index,
            "reason": reason,
        }

        species_changes, new_species, region_changes = self._apply_variant(best_index, rng)
        state["event"] = daily_event_for(now.date(), regions=state["regions"])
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

        event = state["event"]
        neon_message = (
            f"Pokolenie {generation}. Wydarzenie: {event['title']} ({event['region']}). "
            f"Świat Meta Universum żyje i uczy się."
        )
        species_summary = ", ".join(
            f"{s['name']} {s['fitness']:.2f}" for s in state["species"])
        admin_text = (
            f"NEON — ewolucja świata: {neon_message} "
            f"Wybrany wariant: {chosen_name} (wynik {best_score:.2f}). "
            f"Gatunki: {species_summary}. "
            + (f"Nowy gatunek: {new_species['name']} (fitness {new_species['fitness']:.2f}). "
               if new_species else "")
            + f"Korekta algorytmu: {adjustment['adjustment']}."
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
            "new_species": new_species,
            "regions": [dict(r) for r in state["regions"]],
            "region_changes": region_changes,
            "event": dict(event),
            "algorithm_adjustment": adjustment,
            "self_critique": self_critique,
            "neon_message": neon_message,
            "seismic_regions": [r["region"] for r in seismic_regions_of(state["regions"])],
            "last_earthquake": state.get("last_earthquake"),
            "portals": [dict(p) for p in state.get("portals", [])],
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
        path = urlparse(self.path).path.rstrip("/") or "/"
        core = self.server.neon_core
        if path == "/health":
            self._send_json(200, core.health())
        elif path == "/world-state":
            self._send_json(200, core.world_state_view())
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
                    "POST /earthquake",
                    "POST /evolve",
                    "GET /admin/messages",
                    "POST /admin/messages",
                ],
            })
        elif path in ("/deed", "/evolve", "/earthquake"):
            self._send_error_json(405, f"Metoda GET niedozwolona dla {path}; użyj POST.")
        else:
            self._send_error_json(404, f"Nieznana ścieżka: {path}")

    def do_POST(self):
        path = urlparse(self.path).path.rstrip("/") or "/"
        core = self.server.neon_core
        if path == "/deed":
            self._handle_deed(core)
        elif path == "/earthquake":
            self._handle_earthquake(core)
        elif path == "/evolve":
            self._handle_evolve(core)
        elif path == "/admin/messages":
            self._handle_admin_message(core)
        elif path in ("/health", "/world-state"):
            self._send_error_json(405, f"Metoda POST niedozwolona dla {path}; użyj GET.")
        else:
            self._send_error_json(404, f"Nieznana ścieżka: {path}")

    # -- endpointy -------------------------------------------------------------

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
        result = core.register_deed(
            player=player,
            deed=deed,
            region=region,
            client_morality=client_morality,
            client_timestamp=payload.get("timestamp"),
        )
        self._send_json(200, result)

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
        result = core.register_earthquake(region, magnitude, payload.get("timestamp"))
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
    print("Endpointy: GET /health, GET /world-state, POST /deed, POST /earthquake, POST /evolve,", flush=True)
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
