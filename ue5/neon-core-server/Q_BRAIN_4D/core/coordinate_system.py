#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Układ współrzędnych Q-BRAIN 4D: reprezentacja Q = (x, y, z, t).

Specyfikacja Wiktora (Q-BRAIN 4D v1.0):
- Przestrzeń ma trzy współrzędne przestrzenne ``x, y, z`` (metry świata gry,
  zgodne ze środkami regionów QPY SPATIAL / UE5).
- ``t`` jest formalnie zdefiniowaną zmienną czasową: indeksem stanu świata
  (pokolenie NEON-a + znacznik czasu rzeczywistego). ``t`` porządkuje stany
  i pozwala je porównywać; nie jest dodatkową współrzędną przestrzenną.
- Bardzo krótkie przedziały czasu są obsługiwane jako parametry symulacji
  (krok ``dt``, liczba podkroków, horyzont), bez twierdzeń o fizycznych
  obliczeniach w skali attosekundowej.

Zasada fundamentalna koncepcji: geometria musi mieć funkcję, czas musi mieć
formalną definicję, a inteligencja musi być oceniana na podstawie
mierzalnych wyników. Ten moduł realizuje formalną definicję czasu i
geometrię współrzędnych używaną przez kulę, pierścienie i sieć neuronów.
"""

from __future__ import annotations

import copy
import math
from dataclasses import dataclass, field
from datetime import date, datetime

MODEL_NAME = "Q-BRAIN 4D"
MODEL_VERSION = 1  # zgodność API /qbrain/* (wersja modelu w odpowiedziach)
MODEL_RELEASE = "1.0"  # zintegrowana architektura pakietu Q_BRAIN_4D
PACKAGE_VERSION = "1.0"
ARCHITECTURE_VERSION = 2
MODEL_DEFINITION = (
    "Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. "
    "Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne "
    "istnienie dodatkowego wymiaru przestrzennego."
)
FUNDAMENTAL_PRINCIPLE = (
    "Geometria musi mieć funkcję, czas musi mieć formalną definicję, "
    "a inteligencja musi być oceniana na podstawie mierzalnych wyników."
)
SCIENTIFIC_STATUS = (
    "Q-BRAIN 4D jest autorską koncepcją eksperymentalną dla gry Last Neon. "
    "Nie jest potwierdzoną teorią fizyczną ani modelem ludzkiego mózgu; "
    "jej wartość oceniają mierzalne benchmarki (trafność predykcji, "
    "poprawność i czas obliczeń), a nie deklaracje."
)
VERSION_PLAN = [
    {"version": "0.1", "scope": "kula obliczeniowa + neurony ze współrzędnymi XYZ"},
    {"version": "0.2", "scope": "pamięć przestrzenna regionów i wysp"},
    {"version": "0.3", "scope": "pierścienie czasowe A (retrospektywny) i B (prospektywny)"},
    {"version": "0.4", "scope": "dynamiczna sieć neuronów i uczenie wag"},
    {"version": "0.5", "scope": "metapoznanie: generator, krytyk, weryfikator, rewizja, dziennik epistemiczny"},
    {"version": "1.0", "scope": "zintegrowana architektura: kula + pierścienie + sieć + pamięć + metapoznanie + odpowiedzialność + benchmarki"},
]

# Warianty wykonawcze Q-BRAIN (decyzje Wiktora, 2026-12-13):
# C jest wdrożonym punktem startowym projektu; Q jest torem badawczym
# wymagającym rzeczywistego sprzętu kwantowego i algorytmów kwantowych;
# H deleguje wybrane zadania do Q wyłącznie po benchmarkowym wykazaniu
# rzeczywistej przewagi. Bieżący pakiet jest implementacją Q-BRAIN C.
VARIANT_C = "Q-BRAIN C"
VARIANT_Q = "Q-BRAIN Q"
VARIANT_H = "Q-BRAIN H"
IMPLEMENTED_VARIANT = VARIANT_C
VARIANT_PLAN = [
    {
        "variant": VARIANT_C,
        "name_pl": "klasyczny",
        "status": "implemented",
        "role": "punkt startowy projektu; bieżąca implementacja pakietu Q_BRAIN_4D v1.0",
        "hardware": "CPU, GPU (opcjonalnie), pamięć RAM",
        "algorithms": "klasyczne algorytmy obliczeniowe",
    },
    {
        "variant": VARIANT_Q,
        "name_pl": "kwantowy",
        "status": "research_track",
        "role": "wariant badawczy dla określonych operacji, np. optymalizacji wag połączeń i przeszukiwania scenariuszy",
        "hardware": "wymaga rzeczywistych układów kwantowych",
        "algorithms": "wymaga algorytmów kwantowych dopasowanych do operacji",
        "honesty_note": "projekt nie posiada komputera kwantowego; backend Q jest niedostępny do czasu zapewnienia sprzętu i algorytmów",
    },
    {
        "variant": VARIANT_H,
        "name_pl": "hybrydowy",
        "status": "implemented_routing_policy",
        "role": "klasyczny system zarządza pamięcią, przestrzenią i logiką; procesor kwantowy może wykonywać wybrane zadania tylko po wykazaniu rzeczywistej przewagi w benchmarku",
        "hardware": "rdzeń klasyczny C + kandydat kwantowy Q, gdy dostępny",
        "algorithms": "delegowanie per operacja po teście przewagi (jakość i czas); decyzje w księdze odpowiedzialności",
    },
]
QUANTUM_STATUS = (
    "Q-BRAIN Q jest torem badawczym: rzeczywiste układy kwantowe mogą być "
    "użyte tylko do określonych operacji i wymagają sprzętu kwantowego oraz "
    "algorytmów kwantowych. Bez sprzętu system jawnie używa Q-BRAIN C i "
    "oznacza brak przewagi kwantowej w benchmarkach."
)
ENTROPY_STATUS = (
    "Entropia Q-BRAIN jest mierzalnym modelem obliczeniowym gry inspirowanym "
    "naturą i kosmosem (rozkład, nieporządek, termodynamika jako inspiracja), "
    "nie fizyką: entropia naturalna opisuje nieporządek świata gry, a sztuczna "
    "jest kontrolowaną nowością NEON-a z budżetem i celem równowagi porządku i chaosu."
)

# Wirtualna skala Plancka (decyzja Wiktora, 2026-12-13): obliczeniowa
# dyskretyzacja gry inspirowana skalą Plancka. Wirtualna długość Plancka
# jest najmniejszą jednostką siatki obliczeniowej świata gry, a wirtualny
# czas Plancka najmniejszym krokiem siatki czasowej symulacji. Skala jest
# dopasowana do gry (świat 7,5 km), nie do fizyki: nie jest symulacją
# rzeczywistej skali Plancka (10^-35 m) ani obliczeń attosekundowych
# w czasie rzeczywistym.
REAL_PLANCK_LENGTH_M = 1.616255e-35
REAL_PLANCK_TIME_S = 5.391247e-44
VIRTUAL_PLANCK_LENGTH_M = 0.001  # 1 mm świata gry = 1 vP; 1 m = 1000 vP
VIRTUAL_PLANCK_TIME_GENERATIONS = 1.0 / 1024.0  # 1/1024 pokolenia NEON-a
PLANCK_STEPS_PER_GENERATION = 1024
VP_PER_METER = 1000
WORLD_CELL_M = 1.0
WORLD_CELL_PLANCK_LENGTHS = VP_PER_METER  # komórka świata 1 m = 1000 vP
REGION_SIZE_M = 1500.0
WORLD_SIZE_M = 7500.0
PLANCK_STATUS = (
    "Wirtualna skala Plancka Q-BRAIN jest obliczeniową dyskretyzacją gry "
    "inspirowaną skalą Plancka i dopasowaną do świata Last Neon: wirtualna "
    "jednostka Plancka (vP = 0,001 m świata gry; komórka świata 1 m = 1000 vP) "
    "i wirtualny czas Plancka (1/1024 pokolenia) są najmniejszymi jednostkami "
    "siatki obliczeniowej 3D/4D. Nie jest to symulacja fizyki w rzeczywistej "
    "skali Plancka (10^-35 m) ani obliczenia attosekundowe w czasie "
    "rzeczywistym; bardzo krótkie przedziały czasu pozostają parametrami symulacji."
)
PLANCK_LOD_LEVELS = [
    {"lod": "planck", "name_pl": "siatka Plancka", "cell_m": VIRTUAL_PLANCK_LENGTH_M,
     "planck_lengths": 1, "use": "najmniejsza jednostka obliczeniowa; kwantyzacja współrzędnych Q"},
    {"lod": "microcell", "name_pl": "komórka świata", "cell_m": 1.0,
     "planck_lengths": 1000, "use": "komórka świata: blok terenu/budowy, pozycje postaci, węzły siatki neuronów, pola lokalne"},
    {"lod": "voxel", "name_pl": "woksel", "cell_m": 5.0,
     "planck_lengths": 5000, "use": "obiekty, budynki, zasięgi broni i zaklęć"},
    {"lod": "chunk", "name_pl": "chunk", "cell_m": 25.0,
     "planck_lengths": 25000, "use": "teren, roślinność, lokalne zdarzenia i adaptacyjna siatka neuronów"},
    {"lod": "district", "name_pl": "dzielnica", "cell_m": 150.0,
     "planck_lengths": 150000, "use": "miasta powiatowe, porty, POI i pola QPY"},
    {"lod": "region", "name_pl": "region", "cell_m": REGION_SIZE_M,
     "planck_lengths": 1500000, "use": "regiony Meta Universum: poziomy neon/magia/zagrożenie, pogoda, sejsmika"},
    {"lod": "island", "name_pl": "wyspa", "cell_m": 4500.0,
     "planck_lengths": 4500000, "use": "wyspy archipelagu: podróże, izolacja, migracje"},
    {"lod": "world", "name_pl": "świat", "cell_m": WORLD_SIZE_M,
     "planck_lengths": 7500000, "use": "cały świat gry 7,5 × 7,5 km (obwód ok. 30 km, obejście ok. 5–6 h marszu)"},
]
PLANCK_LOD_BY_NAME = {level["lod"]: level for level in PLANCK_LOD_LEVELS}

# ---------------------------------------------------------------------------
# Skala gry Last Neon (decyzja Wiktora, 2026-12-13)
# ---------------------------------------------------------------------------
# Skala przestrzenna od najmniejszej: vP -> komórka świata -> obiekt/postać
# -> strefa/POI -> wyspa -> świat Meta Universum. Skala czasowa: makro-czas
# gry (30 FPS, czas rzeczywisty dzień/noc, pokolenie = 1 dzień) oraz drugi
# czas obliczeniowy: atto-czas (mikro-kroki wykonania kodu; silnik przeskakuje
# puste kroki do następnego działania/funkcji). Atto jest parametrem
# symulacji, nie rzeczywistymi obliczeniami attosekundowymi.
PLAYER_HEIGHT_M = 1.8
BUILDING_MIN_M = 5.0
BUILDING_MAX_M = 30.0
TREE_MIN_M = 3.0
TREE_MAX_M = 15.0
POI_MIN_M = 50.0
POI_MAX_M = 500.0
ISLAND_MIN_M = 1000.0
ISLAND_MAX_M = 3000.0
ISLAND_NOMINAL_M = 2000.0  # nominalna wyspa do konwersji jednostek (zakres 1–3 km)
ISLAND_COUNT = 7
WORLD_WIDTH_M = WORLD_SIZE_M
WORLD_PERIMETER_M = 30000.0
WALK_SPEED_M_S = 1.4
WORLD_WALK_AROUND_SECONDS = WORLD_PERIMETER_M / WALK_SPEED_M_S
WORLD_WALK_AROUND_HOURS = WORLD_WALK_AROUND_SECONDS / 3600.0

MACRO_FPS = 30
MACRO_FRAME_SECONDS = 1.0 / MACRO_FPS
DAY_SECONDS = 86400.0
GENERATION_DAYS = 1.0
CORPSE_DECAY_MIN_MINUTES = 30.0
CORPSE_DECAY_MAX_MINUTES = 180.0
ATTO_TICKS_PER_MACRO_FRAME = 1_000_000
ATTO_TICKS_PER_SECOND = MACRO_FPS * ATTO_TICKS_PER_MACRO_FRAME
ATTO_TICKS_PER_DAY = int(DAY_SECONDS * ATTO_TICKS_PER_SECOND)
ATTO_TICKS_PER_GENERATION = ATTO_TICKS_PER_DAY
ATTO_SLOTS_PER_GENERATION = PLANCK_STEPS_PER_GENERATION
ATTO_STATUS = (
    "Atto-czas jest drugim, obliczeniowym czasem Q-BRAIN: najmniejsze kroki "
    "wykonania kodu są znacznikami zdarzeń, a silnik nie wykonuje pustych "
    "kroków — przeskakuje do następnego działania/funkcji (event-driven). "
    "Makro-czas prezentuje wynik graczowi (30 FPS, dzień/noc z zegara "
    "rzeczywistego). Atto jest parametrem symulacji, nie rzeczywistymi "
    "obliczeniami attosekundowymi."
)

SPATIAL_SCALE_LEVELS = [
    {"level": 0, "name_pl": "wirtualna jednostka Plancka (vP)", "size_m": VIRTUAL_PLANCK_LENGTH_M,
     "size_vp": 1, "examples": "najmniejsza komórka obliczeniowa siatki 3D/4D (parametr symulacji)"},
    {"level": 1, "name_pl": "komórka świata", "size_m": WORLD_CELL_M,
     "size_vp": VP_PER_METER, "examples": "blok terenu/budowy; 1 m gry = 1000 vP (stała kalibrowana benchmarkiem kosztu siatki)"},
    {"level": 2, "name_pl": "obiekt/postać", "size_m_range": [PLAYER_HEIGHT_M, BUILDING_MAX_M],
     "size_vp_range": [int(PLAYER_HEIGHT_M * VP_PER_METER), int(BUILDING_MAX_M * VP_PER_METER)],
     "examples": "gracz ok. 1,8 m; budynek 5–30 m; drzewo 3–15 m"},
    {"level": 3, "name_pl": "strefa/POI", "size_m_range": [POI_MIN_M, POI_MAX_M],
     "size_vp_range": [int(POI_MIN_M * VP_PER_METER), int(POI_MAX_M * VP_PER_METER)],
     "examples": "strefy aktywności, POI, porty, lokalne pola QPY"},
    {"level": 4, "name_pl": "wyspa", "size_m_range": [ISLAND_MIN_M, ISLAND_MAX_M],
     "size_vp_range": [int(ISLAND_MIN_M * VP_PER_METER), int(ISLAND_MAX_M * VP_PER_METER)],
     "examples": "wyspy archipelagu (7 wysp); podróże morzem, mostami i portalami"},
    {"level": 5, "name_pl": "świat Meta Universum", "size_m": WORLD_SIZE_M,
     "size_vp": int(WORLD_SIZE_M * VP_PER_METER),
     "examples": "ok. 7,5 × 7,5 km; obwód ok. 30 km; obejście ok. 5–6 h marszu przy 1,4 m/s"},
]

TIME_SCALE_LEVELS = [
    {"name_pl": "atto-czas", "unit": "atto tick", "definition": "najmniejszy krok wykonania kodu; zdarzenia mają znaczniki atto, puste kroki są przeskakiwane"},
    {"name_pl": "wirtualny czas Plancka", "unit": "1/1024 pokolenia", "definition": "najmniejszy indeks stanu t w Q=(x,y,z,t) na siatce czasowej symulacji"},
    {"name_pl": "krok symulacji makro", "unit": "1/30 s", "definition": "30 FPS; czas świata = czas rzeczywisty (dzień/noc z zegara gracza)"},
    {"name_pl": "rozkład ciał", "unit": "30 min–3 h czasu gry", "definition": "ciała nie znikają od razu; rozkładają się w czasie gry"},
    {"name_pl": "pokolenie ewolucji NEON-a", "unit": "1 dzień", "definition": "cykl ewolucji świata i decyzji NEON-a"},
]

NEURAL_LOD_LEVELS = [
    {"lod": "local", "name_pl": "lokalna (strefa gracza)", "cell_m": 1.0,
     "spacing": "węzły co komórkę świata w strefach aktywnych", "use": "strefa gracza, zdarzenia, walka, budowa"},
    {"lod": "island", "name_pl": "wyspowa", "cell_m": 25.0,
     "spacing": "węzły co chunk; gęściej przy portach, POI i migracjach", "use": "wyspa: podróże, migracje, handel, portale"},
    {"lod": "world", "name_pl": "światowa", "cell_m": 150.0,
     "spacing": "węzły co dzielnicę/region; rzadziej w pustych obszarach", "use": "cały Meta Universum: pogoda, sejsmika, ewolucja, entropia"},
]

TIMELINE_MAX_ENTRIES = 240
DECISION_LOG_MAX_ENTRIES = 80
ANALYSIS_LOG_MAX_ENTRIES = 80
EPISTEMIC_JOURNAL_MAX_ENTRIES = 400

# Statusy epistemiczne: fakty zaobserwowane są zawsze oddzielone od
# przewidywań, hipotez i symulacji (w tym scenariuszy kontrfaktycznych).
EPISTEMIC_OBSERVED_FACT = "observed_fact"
EPISTEMIC_PREDICTION = "prediction"
EPISTEMIC_HYPOTHESIS = "hypothesis"
EPISTEMIC_SIMULATION = "simulation"
EPISTEMIC_COUNTERFACTUAL = "counterfactual"
EPISTEMIC_STATUSES = (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_SIMULATION,
    EPISTEMIC_COUNTERFACTUAL,
)

DEFAULT_CONTRACT = {
    "deed_weights": {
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
    },
    "fate_pure_threshold": 30.0,
    "fate_guilty_threshold": -30.0,
    "morality_min": -100.0,
    "morality_max": 100.0,
    "variant_names": ["łagodny", "zrównoważony", "odważny"],
    "variant_mutation_scales": [0.04, 0.09, 0.18],
    "always_seismic_safe": ["BielskoBiala", "Wroclaw"],
    "region_display_pl": {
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
    },
}

REGION_FIELDS = ("neon_level", "magic_level", "danger", "vegetation")
REGION_ALL_FIELDS = REGION_FIELDS + ("seismic_activity",)

# Środki regionów w metrach — zgodne z QPY SPATIAL (REGION_CENTERS_M)
# i UWorldMapSubsystem UE5 (cm / 100). Geometria ma funkcję: te współrzędne
# pozycjonują neurony regionów w kuli, węzły przestrzenne i pola QPY.
REGION_CENTERS_M = {
    "BielskoBiala": {"x": -3000.0, "y": 0.0, "z": 0.0},
    "Krakow": {"x": -1500.0, "y": 1500.0, "z": 0.0},
    "Wroclaw": {"x": 0.0, "y": -1500.0, "z": 0.0},
    "Warszawa": {"x": 1500.0, "y": 1500.0, "z": 0.0},
    "Gdansk": {"x": 3000.0, "y": 0.0, "z": 0.0},
    "Poznan": {"x": 1500.0, "y": -1500.0, "z": 0.0},
    "Lodz": {"x": 0.0, "y": 0.0, "z": 0.0},
    "Szczecin": {"x": 3000.0, "y": -3000.0, "z": 0.0},
    "Lublin": {"x": 0.0, "y": 3000.0, "z": 0.0},
    "Katowice": {"x": -1500.0, "y": 0.0, "z": 0.0},
    "Bialystok": {"x": 3000.0, "y": 3000.0, "z": 0.0},
    "Rzeszow": {"x": -1500.0, "y": 3000.0, "z": 0.0},
    "Torun": {"x": 1500.0, "y": 0.0, "z": 0.0},
    "Bydgoszcz": {"x": 3000.0, "y": -1500.0, "z": 0.0},
    "Opole": {"x": -1500.0, "y": -1500.0, "z": 0.0},
    "Kielce": {"x": 0.0, "y": 1500.0, "z": 0.0},
    "Olsztyn": {"x": 3000.0, "y": 1500.0, "z": 0.0},
    "GorzowWielkopolski": {"x": 1500.0, "y": -3000.0, "z": 0.0},
    "ZielonaGora": {"x": 0.0, "y": -3000.0, "z": 0.0},
}
NEON_HOUSE_POSITION_M = {"x": -2550.0, "y": 600.0, "z": 120.0}
WORLD_HALF_SIZE_M = 3750.0

# Archipelag (zgodny z archipelago.py; kopia zapasowa, gdy moduł niedostępny).
REGION_ISLAND_FALLBACK = {
    "BielskoBiala": "South", "Katowice": "South", "Krakow": "South", "Rzeszow": "South",
    "Warszawa": "Central", "Lodz": "Central",
    "Wroclaw": "West", "Poznan": "West", "Opole": "West",
    "GorzowWielkopolski": "West", "ZielonaGora": "West",
    "Gdansk": "North", "Szczecin": "North", "Bydgoszcz": "North", "Torun": "North",
    "Olsztyn": "Lakes", "Bialystok": "Primeval",
    "Lublin": "East", "Kielce": "East",
}
ISLAND_DISPLAY_PL = {
    "South": "Wyspa Południowa",
    "Central": "Wyspa Centralna",
    "West": "Wyspa Zachodnia",
    "North": "Wyspa Północna",
    "Lakes": "Wyspa Jezior",
    "Primeval": "Wyspa Puszczy",
    "East": "Wyspa Wschodnia",
}


def merge_contract(contract=None):
    """Łączy kontrakt wywołującego z domyślnym kontraktem Q-BRAIN."""
    merged = copy.deepcopy(DEFAULT_CONTRACT)
    if contract:
        for key, value in contract.items():
            merged[key] = copy.deepcopy(value)
    return merged


def _contract(contract=None):
    return merge_contract(contract)


def now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _now_iso():
    return now_iso()


def clamp_value(value, low, high):
    return max(low, min(high, value))


def _clamp(value, low, high):
    return clamp_value(value, low, high)


def round_value(value, digits=4):
    return round(float(value), digits)


def _round(value, digits=4):
    return round_value(value, digits)


def date_value(value):
    if isinstance(value, date) and not isinstance(value, datetime):
        return value
    if isinstance(value, datetime):
        return value.date()
    return datetime.now().date()


def _date_value(value):
    return date_value(value)


def timestamp_date(timestamp):
    if not isinstance(timestamp, str) or not timestamp:
        return None
    return timestamp[:10]


def _timestamp_date(timestamp):
    return timestamp_date(timestamp)


def region_display(region, contract=None):
    contract = merge_contract(contract)
    return contract["region_display_pl"].get(region, region)


def _region_display(region, contract):
    return region_display(region, contract)


def seismic_regions(regions):
    return [r for r in regions if int(r.get("seismic_activity", 0)) > 0]


def _seismic_regions(regions):
    return seismic_regions(regions)


def seismic_max(region_count):
    return max(1, region_count // 3)


def _seismic_max(region_count):
    return seismic_max(region_count)


@dataclass(frozen=True)
class Coordinate4D:
    """Punkt Q = (x, y, z, t): przestrzeń 3D + indeks stanu t."""

    x: float = 0.0
    y: float = 0.0
    z: float = 0.0
    t_generation: int = 0
    t_timestamp: str | None = None
    region: str | None = None
    island: str | None = None

    def as_dict(self):
        return {
            "x": round_value(self.x, 3),
            "y": round_value(self.y, 3),
            "z": round_value(self.z, 3),
            "t": {
                "generation": int(self.t_generation),
                "timestamp": self.t_timestamp,
                "date": timestamp_date(self.t_timestamp),
                "definition": "indeks stanu świata (zmienna obliczeniowa)",
            },
            "region": self.region,
            "island": self.island,
            "planck_grid": planck_grid_index(self, lod="microcell"),
        }

    def planck_indices(self, lod="microcell"):
        """Indeksy węzła siatki Plancka (ix, iy, iz, kroki czasu) dla punktu Q."""
        return planck_grid_index(self, lod=lod)

    def quantized(self, lod="microcell"):
        """Punkt Q przyciągnięty do siatki Plancka na danym poziomie LOD."""
        return quantize_coordinate4d(self, lod=lod)

    def spatial_distance(self, other):
        return math.sqrt(
            (self.x - other.x) ** 2 + (self.y - other.y) ** 2 + (self.z - other.z) ** 2
        )

    def temporal_distance(self, other):
        """Odległość w zmiennej t mierzona w pokoleniach (nie w metrach)."""
        return abs(int(self.t_generation) - int(other.t_generation))

    def offset(self, dx=0.0, dy=0.0, dz=0.0, dt_generations=0):
        return Coordinate4D(
            x=self.x + dx,
            y=self.y + dy,
            z=self.z + dz,
            t_generation=int(self.t_generation) + int(dt_generations),
            t_timestamp=self.t_timestamp,
            region=self.region,
            island=self.island,
        )


@dataclass
class TimeStepParameters:
    """Parametry kroku symulacji w zmiennej t.

    Bardzo krótkie przedziały czasu są parametrami obliczeniowymi
    (``dt_generations`` może być ułamkiem pokolenia, ``substeps`` dzieli
    krok na podkroki). Model nie twierdzi, że wykonuje fizyczne obliczenia
    w skali attosekundowej — precyzja dotyczy rozdzielczości symulacji gry.
    """

    dt_generations: float = 1.0
    substeps: int = 1
    horizon_generations: int = 5
    uncertainty_growth: float = 0.055
    planck_steps_per_generation: int = PLANCK_STEPS_PER_GENERATION

    def __post_init__(self):
        # Najmniejszy krok symulacji to wirtualny czas Plancka
        # (1/1024 pokolenia); krótsze przedziały są parametrami symulacji,
        # nie twierdzeniem o obliczeniach attosekundowych.
        self.planck_steps_per_generation = int(clamp_value(int(self.planck_steps_per_generation), 1, 1_000_000))
        min_dt = 1.0 / self.planck_steps_per_generation
        self.dt_generations = clamp_value(float(self.dt_generations), min_dt, 25.0)
        self.substeps = int(clamp_value(int(self.substeps), 1, 1000))
        self.horizon_generations = int(clamp_value(int(self.horizon_generations), 1, 25))

    def substep_dt(self):
        return self.dt_generations / self.substeps

    def dt_planck_steps(self):
        """Krok dt wyrażony w wirtualnych czasach Plancka (krokach siatki t)."""
        return max(1, int(round(self.dt_generations * self.planck_steps_per_generation)))

    def quantized_dt(self):
        """dt przyciągnięte do siatki czasowej Plancka."""
        return self.dt_planck_steps() / self.planck_steps_per_generation

    def horizon_planck_steps(self):
        return int(self.horizon_generations * self.planck_steps_per_generation)

    def offsets(self):
        """Kolejne przesunięcia t (w pokoleniach) dla horyzontu projekcji."""
        return [round_value(self.dt_generations * i, 6) for i in range(1, self.horizon_generations + 1)]

    def planck_offsets(self):
        """Przesunięcia t w wirtualnych czasach Plancka (siatka czasowa 4D)."""
        step = self.dt_planck_steps()
        return [step * i for i in range(1, self.horizon_generations + 1)]

    def uncertainty_at(self, offset, mutation_scale=0.09):
        return round_value(
            clamp_value(0.08 + math.sqrt(max(0.0, float(offset))) * self.uncertainty_growth + mutation_scale * 0.8, 0.0, 0.85)
        )

    def as_dict(self):
        return {
            "dt_generations": self.dt_generations,
            "substeps": self.substeps,
            "substep_dt": round_value(self.substep_dt(), 9),
            "horizon_generations": self.horizon_generations,
            "virtual_planck_time_generations": VIRTUAL_PLANCK_TIME_GENERATIONS,
            "planck_steps_per_generation": self.planck_steps_per_generation,
            "dt_planck_steps": self.dt_planck_steps(),
            "quantized_dt_generations": round_value(self.quantized_dt(), 9),
            "horizon_planck_steps": self.horizon_planck_steps(),
            "macro_frame_seconds": round_value(MACRO_FRAME_SECONDS, 9),
            "macro_fps": MACRO_FPS,
            "atto_ticks_per_macro_frame": ATTO_TICKS_PER_MACRO_FRAME,
            "atto_ticks_per_generation": ATTO_TICKS_PER_GENERATION,
            "atto_slots_per_generation": ATTO_SLOTS_PER_GENERATION,
            "atto_status": ATTO_STATUS,
            "time_definition": "t jest indeksem stanu; krótkie przedziały są parametrami symulacji na wirtualnej siatce czasowej Plancka, nie twierdzeniem fizycznym",
        }


def planck_lod_level(lod="microcell"):
    """Poziom szczegółowości siatki Plancka (nazwa albo rozmiar komórki w m)."""
    if isinstance(lod, (int, float)):
        return {"lod": "custom", "name_pl": "komórka niestandardowa",
                "cell_m": float(lod), "planck_lengths": round_value(float(lod) / VIRTUAL_PLANCK_LENGTH_M, 3),
                "use": "komórka podana przez wywołującego"}
    return PLANCK_LOD_BY_NAME.get(str(lod), PLANCK_LOD_BY_NAME["microcell"])


def meters_to_planck_lengths(value_m):
    return round_value(float(value_m) / VIRTUAL_PLANCK_LENGTH_M, 3)


def planck_lengths_to_meters(planck_lengths):
    return round_value(float(planck_lengths) * VIRTUAL_PLANCK_LENGTH_M, 6)


def generations_to_planck_steps(generations):
    return int(round(float(generations) * PLANCK_STEPS_PER_GENERATION))


def planck_steps_to_generations(planck_steps):
    return round_value(int(planck_steps) / PLANCK_STEPS_PER_GENERATION, 9)


def quantize_value_to_planck_grid(value_m, lod="microcell"):
    """Kwantyzuje współrzędną w metrach do węzła siatki Plancka (LOD)."""
    cell = float(planck_lod_level(lod)["cell_m"])
    return round_value(round(float(value_m) / cell) * cell, 6)


def planck_grid_index(position, lod="microcell"):
    """Indeksy siatki Plancka punktu Q: (ix, iy, iz) oraz krok czasu t."""
    level = planck_lod_level(lod)
    cell = float(level["cell_m"])
    return {
        "lod": level["lod"],
        "cell_m": cell,
        "cell_planck_lengths": level["planck_lengths"],
        "ix": int(round(float(position.x) / cell)),
        "iy": int(round(float(position.y) / cell)),
        "iz": int(round(float(position.z) / cell)),
        "t_planck_steps": generations_to_planck_steps(position.t_generation),
        "virtual_planck_length_m": VIRTUAL_PLANCK_LENGTH_M,
        "virtual_planck_time_generations": VIRTUAL_PLANCK_TIME_GENERATIONS,
    }


def quantize_coordinate4d(position, lod="microcell"):
    """Przyciąga Q=(x,y,z,t) do siatki Plancka; t pozostaje indeksem stanu."""
    return Coordinate4D(
        x=quantize_value_to_planck_grid(position.x, lod),
        y=quantize_value_to_planck_grid(position.y, lod),
        z=quantize_value_to_planck_grid(position.z, lod),
        t_generation=int(position.t_generation),
        t_timestamp=position.t_timestamp,
        region=position.region,
        island=position.island,
    )


@dataclass
class VirtualPlanckScale:
    """Wirtualna skala Plancka gry: dyskretyzacja obliczeniowa świata 7,5 km."""

    virtual_length_m: float = VIRTUAL_PLANCK_LENGTH_M
    virtual_time_generations: float = VIRTUAL_PLANCK_TIME_GENERATIONS
    world_cell_planck_lengths: int = WORLD_CELL_PLANCK_LENGTHS
    region_size_m: float = REGION_SIZE_M
    world_size_m: float = WORLD_SIZE_M

    def meters_to_planck(self, value_m):
        return round_value(float(value_m) / self.virtual_length_m, 3)

    def planck_to_meters(self, planck_lengths):
        return round_value(float(planck_lengths) * self.virtual_length_m, 6)

    def time_to_planck_steps(self, generations):
        return int(round(float(generations) / self.virtual_time_generations))

    def planck_steps_to_time(self, planck_steps):
        return round_value(int(planck_steps) * self.virtual_time_generations, 9)

    def quantize(self, position, lod="microcell"):
        return quantize_coordinate4d(position, lod=lod)

    def lod_levels(self):
        return copy.deepcopy(PLANCK_LOD_LEVELS)

    def as_dict(self):
        return {
            "model": "wirtualna skala Plancka Q-BRAIN",
            "status": PLANCK_STATUS,
            "virtual_planck_length_m": self.virtual_length_m,
            "virtual_planck_time_generations": self.virtual_time_generations,
            "planck_steps_per_generation": PLANCK_STEPS_PER_GENERATION,
            "world_cell_m": round_value(self.virtual_length_m * self.world_cell_planck_lengths, 6),
            "world_cell_planck_lengths": self.world_cell_planck_lengths,
            "region_size_m": self.region_size_m,
            "region_planck_lengths": self.meters_to_planck(self.region_size_m),
            "world_size_m": self.world_size_m,
            "world_planck_lengths": self.meters_to_planck(self.world_size_m),
            "real_planck_length_m_reference": REAL_PLANCK_LENGTH_M,
            "real_planck_time_s_reference": REAL_PLANCK_TIME_S,
            "lod_levels": self.lod_levels(),
            "quantization": "Q=(x,y,z,t) jest kwantowane do siatki Plancka; t jest indeksem stanu mierzonym w wirtualnych czasach Plancka",
        }


VIRTUAL_PLANCK_SCALE = VirtualPlanckScale()


def virtual_planck_scale():
    return VIRTUAL_PLANCK_SCALE.as_dict()


def meters_to_vp(value_m):
    """Metry gry -> wirtualne jednostki Plancka (1 m = 1000 vP)."""
    return round_value(float(value_m) * VP_PER_METER, 3)


def vp_to_meters(vp):
    """Wirtualne jednostki Plancka -> metry gry."""
    return round_value(float(vp) / VP_PER_METER, 9)


def meters_to_world_cells(value_m):
    return round_value(float(value_m) / WORLD_CELL_M, 6)


def world_cells_to_meters(cells):
    return round_value(float(cells) * WORLD_CELL_M, 6)


def meters_to_islands_nominal(value_m):
    """Metry -> nominalne wyspy (1 nominalna wyspa = 2000 m; zakres 1–3 km)."""
    return round_value(float(value_m) / ISLAND_NOMINAL_M, 6)


def islands_nominal_to_meters(islands):
    return round_value(float(islands) * ISLAND_NOMINAL_M, 6)


def convert_length(value, from_unit, to_unit):
    """Konwersja długości między vP, m, komórką świata, wyspą nominalną i światem."""
    units_m = {
        "vp": VIRTUAL_PLANCK_LENGTH_M,
        "vP": VIRTUAL_PLANCK_LENGTH_M,
        "planck": VIRTUAL_PLANCK_LENGTH_M,
        "m": 1.0,
        "meter": 1.0,
        "metres": 1.0,
        "cell": WORLD_CELL_M,
        "world_cell": WORLD_CELL_M,
        "komórka": WORLD_CELL_M,
        "island": ISLAND_NOMINAL_M,
        "wyspa": ISLAND_NOMINAL_M,
        "world": WORLD_SIZE_M,
        "świat": WORLD_SIZE_M,
    }
    if from_unit not in units_m or to_unit not in units_m:
        raise ValueError(f"Nieznana jednostka długości: {from_unit} -> {to_unit}")
    meters = float(value) * units_m[from_unit]
    return round_value(meters / units_m[to_unit], 9)


def spatial_scale_level_for_size(size_m):
    """Poziom skali przestrzennej dla rozmiaru obiektu/obszaru w metrach."""
    size = abs(float(size_m))
    if size <= VIRTUAL_PLANCK_LENGTH_M * 1.5:
        return copy.deepcopy(SPATIAL_SCALE_LEVELS[0])
    if size <= 2.0:
        return copy.deepcopy(SPATIAL_SCALE_LEVELS[1])
    if size <= BUILDING_MAX_M:
        return copy.deepcopy(SPATIAL_SCALE_LEVELS[2])
    if size <= POI_MAX_M:
        return copy.deepcopy(SPATIAL_SCALE_LEVELS[3])
    if size <= ISLAND_MAX_M:
        return copy.deepcopy(SPATIAL_SCALE_LEVELS[4])
    return copy.deepcopy(SPATIAL_SCALE_LEVELS[5])


def macro_seconds_to_frames(seconds):
    return round_value(float(seconds) / MACRO_FRAME_SECONDS, 6)


def frames_to_macro_seconds(frames):
    return round_value(float(frames) * MACRO_FRAME_SECONDS, 9)


def macro_seconds_to_atto(seconds):
    return int(round(float(seconds) * ATTO_TICKS_PER_SECOND))


def atto_to_macro_seconds(atto):
    return round_value(int(atto) / ATTO_TICKS_PER_SECOND, 12)


def generation_to_atto(generation, seconds_of_day=0.0):
    """Pokolenie + sekunda doby -> znacznik atto (początek pokolenia + offset)."""
    return int(int(generation) * ATTO_TICKS_PER_GENERATION + macro_seconds_to_atto(seconds_of_day))


def atto_to_generation_fraction(atto):
    return round_value(int(atto) / ATTO_TICKS_PER_GENERATION, 12)


def game_time_to_t(generation, seconds_of_day=0.0):
    """Czas gry -> indeks t (pokolenie + ułamek doby) i znacznik atto."""
    seconds = clamp_value(float(seconds_of_day), 0.0, DAY_SECONDS)
    return {
        "t_generation": int(generation),
        "t_fraction": round_value(int(generation) + seconds / DAY_SECONDS, 9),
        "seconds_of_day": round_value(seconds, 6),
        "macro_frame": macro_seconds_to_frames(seconds),
        "atto": generation_to_atto(generation, seconds),
        "planck_steps": generations_to_planck_steps(seconds / DAY_SECONDS),
        "definition": "t jest indeksem stanu; atto jest obliczeniowym mikro-czasem wykonania kodu",
    }


def t_to_game_time(t_fraction):
    """Indeks t (pokolenie + ułamek doby) -> czas gry, klatki makro i atto."""
    value = float(t_fraction)
    generation = int(value // 1) if value >= 0 else 0
    fraction = value - generation
    seconds = fraction * DAY_SECONDS
    return {
        "t_generation": generation,
        "t_fraction": round_value(value, 9),
        "seconds_of_day": round_value(seconds, 6),
        "hours_of_day": round_value(seconds / 3600.0, 6),
        "macro_frame": macro_seconds_to_frames(seconds),
        "atto": generation_to_atto(generation, seconds),
        "planck_steps": generations_to_planck_steps(fraction),
    }


def game_scale():
    """Pełna skala gry Last Neon: przestrzeń, czas makro/atto i LOD neuronów."""
    return {
        "model": "Skala gry Last Neon",
        "spatial_levels": copy.deepcopy(SPATIAL_SCALE_LEVELS),
        "time_levels": copy.deepcopy(TIME_SCALE_LEVELS),
        "neural_lod_levels": copy.deepcopy(NEURAL_LOD_LEVELS),
        "constants": {
            "vp_per_meter": VP_PER_METER,
            "virtual_planck_length_m": VIRTUAL_PLANCK_LENGTH_M,
            "world_cell_m": WORLD_CELL_M,
            "world_cell_vp": WORLD_CELL_PLANCK_LENGTHS,
            "player_height_m": PLAYER_HEIGHT_M,
            "building_m_range": [BUILDING_MIN_M, BUILDING_MAX_M],
            "tree_m_range": [TREE_MIN_M, TREE_MAX_M],
            "poi_m_range": [POI_MIN_M, POI_MAX_M],
            "island_m_range": [ISLAND_MIN_M, ISLAND_MAX_M],
            "island_nominal_m": ISLAND_NOMINAL_M,
            "island_count": ISLAND_COUNT,
            "world_size_m": WORLD_SIZE_M,
            "world_perimeter_m": WORLD_PERIMETER_M,
            "walk_speed_m_s": WALK_SPEED_M_S,
            "world_walk_around_hours": round_value(WORLD_WALK_AROUND_HOURS, 3),
            "macro_fps": MACRO_FPS,
            "macro_frame_seconds": round_value(MACRO_FRAME_SECONDS, 9),
            "generation_days": GENERATION_DAYS,
            "corpse_decay_minutes_range": [CORPSE_DECAY_MIN_MINUTES, CORPSE_DECAY_MAX_MINUTES],
            "atto_ticks_per_macro_frame": ATTO_TICKS_PER_MACRO_FRAME,
            "atto_ticks_per_second": ATTO_TICKS_PER_SECOND,
            "atto_ticks_per_generation": ATTO_TICKS_PER_GENERATION,
            "atto_slots_per_generation": ATTO_SLOTS_PER_GENERATION,
        },
        "atto_status": ATTO_STATUS,
        "planck_status": PLANCK_STATUS,
        "calibration_note": "Stała 1 m = 1000 vP jest parametrem symulacji; benchmarki kosztu siatki kalibrują gęstości LOD, nie zmieniają znaczenia metra gry.",
    }


# ---------------------------------------------------------------------------
# Dokładne operacje 3D i 4D na siatce Plancka
# ---------------------------------------------------------------------------

def spatial_vector(a, b):
    """Wektor 3D a->b w metrach i wirtualnych długościach Plancka."""
    dx, dy, dz = float(b.x - a.x), float(b.y - a.y), float(b.z - a.z)
    return {
        "dx_m": round_value(dx, 6), "dy_m": round_value(dy, 6), "dz_m": round_value(dz, 6),
        "dx_planck": meters_to_planck_lengths(dx),
        "dy_planck": meters_to_planck_lengths(dy),
        "dz_planck": meters_to_planck_lengths(dz),
        "length_m": round_value(math.sqrt(dx * dx + dy * dy + dz * dz), 6),
        "length_planck": meters_to_planck_lengths(math.sqrt(dx * dx + dy * dy + dz * dz)),
    }


def spatial_distance_planck(a, b, lod="microcell"):
    """Odległość 3D: euklidesowa, siatkowa (Manhattan/Chebyshev) i kroki LOD."""
    vector = spatial_vector(a, b)
    cell = float(planck_lod_level(lod)["cell_m"])
    return {
        "euclidean_m": vector["length_m"],
        "euclidean_planck_lengths": vector["length_planck"],
        "manhattan_m": round_value(abs(vector["dx_m"]) + abs(vector["dy_m"]) + abs(vector["dz_m"]), 6),
        "chebyshev_m": round_value(max(abs(vector["dx_m"]), abs(vector["dy_m"]), abs(vector["dz_m"])), 6),
        "grid_steps": {
            "lod": planck_lod_level(lod)["lod"],
            "cell_m": cell,
            "dx": int(round(vector["dx_m"] / cell)),
            "dy": int(round(vector["dy_m"] / cell)),
            "dz": int(round(vector["dz_m"] / cell)),
        },
        "vector": vector,
    }


def spatial_relation(a, b, lod="microcell"):
    """Relacja przestrzenna dwóch punktów Q na siatce Plancka."""
    distance = spatial_distance_planck(a, b, lod=lod)
    steps = distance["grid_steps"]
    same_cell = steps["dx"] == 0 and steps["dy"] == 0 and steps["dz"] == 0
    neighbor = max(abs(steps["dx"]), abs(steps["dy"]), abs(steps["dz"])) <= 1 and not same_cell
    vector = distance["vector"]
    octant = (
        ("E" if vector["dx_m"] > 0 else "W" if vector["dx_m"] < 0 else "C")
        + ("N" if vector["dy_m"] > 0 else "S" if vector["dy_m"] < 0 else "C")
        + ("U" if vector["dz_m"] > 0 else "D" if vector["dz_m"] < 0 else "C")
    )
    return {
        "same_planck_cell": same_cell,
        "neighbor_cell": neighbor,
        "same_region": bool(a.region and a.region == b.region),
        "same_island": bool(a.island and a.island == b.island),
        "direction_octant": octant,
        "distance": distance,
        "temporal_distance_generations": a.temporal_distance(b),
        "temporal_distance_planck_steps": generations_to_planck_steps(a.temporal_distance(b)),
    }


def midpoint_4d(a, b):
    """Środek odcinka 4D (przestrzeń + indeks czasu jako wartość ciągła)."""
    return Coordinate4D(
        x=(a.x + b.x) / 2.0, y=(a.y + b.y) / 2.0, z=(a.z + b.z) / 2.0,
        t_generation=int(round((a.t_generation + b.t_generation) / 2.0)),
        t_timestamp=a.t_timestamp, region=a.region, island=a.island)


def interpolate_4d(a, b, alpha):
    """Interpolacja trajektorii 4D między stanami Q (alpha 0..1)."""
    alpha = clamp_value(float(alpha), 0.0, 1.0)
    generation = int(round(a.t_generation + (b.t_generation - a.t_generation) * alpha))
    return Coordinate4D(
        x=a.x + (b.x - a.x) * alpha,
        y=a.y + (b.y - a.y) * alpha,
        z=a.z + (b.z - a.z) * alpha,
        t_generation=generation,
        t_timestamp=a.t_timestamp if alpha < 1.0 else b.t_timestamp,
        region=a.region if alpha < 0.5 else b.region,
        island=a.island if alpha < 0.5 else b.island)


def field_at_position(position, sources, falloff="inverse_square", lod="microcell"):
    """Pole przestrzenne w punkcie Q od źródeł (np. pól QPY), na siatce Plancka.

    Źródła: lista dictów z ``position`` (Coordinate4D/dict), ``strength``
    i opcjonalnie ``radius_m``. Wynik jest sumą wkładów z dokładną
    odległością 3D; poza promieniem wkład zanika do zera.
    """
    total = 0.0
    contributions = []
    for source in sources or []:
        raw = source.get("position") if isinstance(source, dict) else None
        if isinstance(raw, Coordinate4D):
            source_pos = raw
        elif isinstance(raw, dict):
            source_pos = Coordinate4D(
                x=float(raw.get("x", 0.0)), y=float(raw.get("y", 0.0)), z=float(raw.get("z", 0.0)),
                t_generation=position.t_generation, region=raw.get("region"), island=raw.get("island"))
        else:
            continue
        strength = float(source.get("strength", 1.0))
        radius = float(source.get("radius_m", 0.0) or 0.0)
        distance = position.spatial_distance(source_pos)
        if radius and distance > radius:
            contribution = 0.0
        elif falloff == "linear":
            contribution = strength * max(0.0, 1.0 - distance / max(1.0, radius or 1500.0))
        else:
            contribution = strength / (1.0 + (distance / 100.0) ** 2)
        total += contribution
        contributions.append({
            "source": source.get("id") or source.get("name") or source.get("kind"),
            "distance_m": round_value(distance, 3),
            "distance_planck_lengths": meters_to_planck_lengths(distance),
            "contribution": round_value(contribution, 6),
            "grid": planck_grid_index(source_pos, lod=lod),
        })
    return {
        "position": position.as_dict(),
        "field_value": round_value(total, 6),
        "falloff": falloff,
        "contributions": contributions,
        "lod": planck_lod_level(lod)["lod"],
    }


def nearest_position(position, candidates):
    """Najbliższy punkt 3D spośród kandydatów (dokładna odległość euklidesowa)."""
    best = None
    best_distance = None
    for candidate in candidates or []:
        distance = position.spatial_distance(candidate)
        if best_distance is None or distance < best_distance:
            best = candidate
            best_distance = distance
    if best is None:
        return None
    return {"position": best.as_dict(), "distance": spatial_distance_planck(position, best)}


def trajectory_4d(points):
    """Metryki trajektorii stanów 4D: droga, czas Plancka, prędkości, kroki."""
    pts = list(points or [])
    if len(pts) < 2:
        return {"points": len(pts), "spatial_path_m": 0.0, "temporal_span_generations": 0,
                "temporal_span_planck_steps": 0, "steps": []}
    steps = []
    path_m = 0.0
    max_step_m = 0.0
    for a, b in zip(pts, pts[1:]):
        distance = spatial_distance_planck(a, b)
        dt_generations = abs(int(b.t_generation) - int(a.t_generation))
        dt_steps = generations_to_planck_steps(dt_generations)
        path_m += distance["euclidean_m"]
        max_step_m = max(max_step_m, distance["euclidean_m"])
        steps.append({
            "from_generation": int(a.t_generation),
            "to_generation": int(b.t_generation),
            "dt_generations": dt_generations,
            "dt_planck_steps": dt_steps,
            "distance_m": distance["euclidean_m"],
            "distance_planck_lengths": distance["euclidean_planck_lengths"],
            "velocity_m_per_generation": round_value(distance["euclidean_m"] / dt_generations, 3) if dt_generations else None,
            "velocity_planck_lengths_per_planck_time": round_value(
                distance["euclidean_planck_lengths"] / dt_steps, 6) if dt_steps else None,
        })
    temporal_span = abs(int(pts[-1].t_generation) - int(pts[0].t_generation))
    return {
        "points": len(pts),
        "spatial_path_m": round_value(path_m, 3),
        "spatial_path_planck_lengths": meters_to_planck_lengths(path_m),
        "temporal_span_generations": temporal_span,
        "temporal_span_planck_steps": generations_to_planck_steps(temporal_span),
        "mean_velocity_m_per_generation": round_value(path_m / temporal_span, 3) if temporal_span else None,
        "max_step_m": round_value(max_step_m, 3),
        "steps": steps,
        "basis": "trajektoria stanów Q=(x,y,z,t) na wirtualnej siatce Plancka; t jest indeksem stanu",
    }


def temporal_grid_offsets(horizon_generations=5, dt_generations=1.0, substeps=1):
    """Siatka czasowa Plancka dla retrospekcji/predykcji (offsety i kroki)."""
    steps = TimeStepParameters(
        dt_generations=dt_generations, substeps=substeps,
        horizon_generations=horizon_generations)
    return {
        "horizon_generations": steps.horizon_generations,
        "dt_generations": steps.dt_generations,
        "dt_planck_steps": steps.dt_planck_steps(),
        "quantized_dt_generations": round_value(steps.quantized_dt(), 9),
        "offsets_generations": steps.offsets(),
        "offsets_planck_steps": steps.planck_offsets(),
        "horizon_planck_steps": steps.horizon_planck_steps(),
        "virtual_planck_time_generations": VIRTUAL_PLANCK_TIME_GENERATIONS,
        "note": "bardzo krótkie przedziały czasu są krokami siatki symulacji, nie obliczeniami attosekundowymi w czasie rzeczywistym",
    }


def island_of_region(region, state=None):
    """Wyspa regionu: najpierw ze stanu/archipelagu, potem z kopii zapasowej."""
    if state is not None:
        arch = state.get("archipelago") if isinstance(state, dict) else None
        if isinstance(arch, dict):
            mapping = arch.get("region_island") or {}
            if region in mapping:
                return mapping[region]
        for item in (state.get("regions") or []) if isinstance(state, dict) else []:
            if isinstance(item, dict) and item.get("region") == region and item.get("island"):
                return item["island"]
    try:
        import archipelago as _archipelago

        return _archipelago.island_of(region)
    except Exception:
        return REGION_ISLAND_FALLBACK.get(region)


def island_display(region_or_island, state=None):
    island = region_or_island
    if island not in ISLAND_DISPLAY_PL:
        island = island_of_region(region_or_island, state)
    return ISLAND_DISPLAY_PL.get(island, island)


def region_position(region, state=None, generation=0, timestamp=None):
    """Współrzędna Q środka regionu (z korektą z QPY, gdy dostępna)."""
    center = None
    try:
        import qpy_spatial as _qpy

        center = _qpy.REGION_CENTERS_M.get(region)
    except Exception:
        center = None
    if center is None:
        center = REGION_CENTERS_M.get(region, {"x": 0.0, "y": 0.0, "z": 0.0})
    return Coordinate4D(
        x=float(center.get("x", 0.0)),
        y=float(center.get("y", 0.0)),
        z=float(center.get("z", 0.0)),
        t_generation=int(generation),
        t_timestamp=timestamp,
        region=region,
        island=island_of_region(region, state),
    )


def neon_house_position(generation=0, timestamp=None):
    return Coordinate4D(
        x=NEON_HOUSE_POSITION_M["x"],
        y=NEON_HOUSE_POSITION_M["y"],
        z=NEON_HOUSE_POSITION_M["z"],
        t_generation=int(generation),
        t_timestamp=timestamp,
        region="BielskoBiala",
        island="South",
    )


def island_position(island_id, state=None, generation=0, timestamp=None):
    """Środek wyspy jako centroid środków jej regionów."""
    regions = [r for r, isl in REGION_ISLAND_FALLBACK.items() if isl == island_id]
    if state is not None and isinstance(state.get("archipelago"), dict):
        for island in state["archipelago"].get("islands", []):
            if isinstance(island, dict) and island.get("id") == island_id:
                regions = list(island.get("regions") or regions)
    points = [region_position(r, state, generation, timestamp) for r in regions]
    if not points:
        return Coordinate4D(t_generation=int(generation), t_timestamp=timestamp, island=island_id)
    return Coordinate4D(
        x=sum(p.x for p in points) / len(points),
        y=sum(p.y for p in points) / len(points),
        z=sum(p.z for p in points) / len(points),
        t_generation=int(generation),
        t_timestamp=timestamp,
        island=island_id,
    )


def temporal_coordinate(state, timestamp=None):
    """Formalny zapis bieżącego t dla stanu świata."""
    timestamp = timestamp or state.get("updated_at") or now_iso()
    generation = int(state.get("generation", 0))
    return {
        "generation": generation,
        "timestamp": timestamp,
        "date": timestamp_date(timestamp),
        "definition": "t jest indeksem stanu świata (zmienna obliczeniowa), nie współrzędną przestrzenną",
        "dual_clock": {
            "macro": {"fps": MACRO_FPS, "frame_seconds": round_value(MACRO_FRAME_SECONDS, 9), "generation_days": GENERATION_DAYS},
            "atto": {"atto_at_generation_start": generation_to_atto(generation), "ticks_per_generation": ATTO_TICKS_PER_GENERATION, "status": ATTO_STATUS},
        },
        "game_scale": game_scale(),
    }


def coordinate_model():
    """Model współrzędnych zapisywany w stanie Q-BRAIN (zgodność API)."""
    return {
        "space": "3D",
        "time": "zmienna obliczeniowa t",
        "physical_extra_spatial_dimension_claim": False,
        "interpretation": "3D + czas jako zmienna obliczeniowa, nie dodatkowy wymiar przestrzenny",
        "representation": "Q = (x, y, z, t)",
        "time_definition": "t jest indeksem stanu świata: pokolenie NEON-a + znacznik czasu rzeczywistego",
        "short_intervals": "bardzo krótkie przedziały czasu są parametrami symulacji (dt, podkroki), bez twierdzeń o obliczeniach attosekundowych",
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "implemented_variant": IMPLEMENTED_VARIANT,
        "variant_plan": copy.deepcopy(VARIANT_PLAN),
        "quantum_status": QUANTUM_STATUS,
        "entropy_status": ENTROPY_STATUS,
        "virtual_planck_scale": virtual_planck_scale(),
        "planck_status": PLANCK_STATUS,
        "game_scale": game_scale(),
        "dual_clock": {
            "macro_time": "czas gry/rzeczywisty: krok 1/30 s, dzień/noc z zegara gracza, pokolenie = 1 dzień",
            "atto_time": ATTO_STATUS,
            "atto_ticks_per_macro_frame": ATTO_TICKS_PER_MACRO_FRAME,
            "atto_ticks_per_generation": ATTO_TICKS_PER_GENERATION,
        },
    }


def spatial_distance(a, b):
    return a.spatial_distance(b)


def transform_region_to_unit_sphere(position, center, radius):
    """Rzut punktu na sferę jednostkową wokół centrum (dla geometrii kuli)."""
    dx, dy, dz = position.x - center.x, position.y - center.y, position.z - center.z
    length = math.sqrt(dx * dx + dy * dy + dz * dz) or 1.0
    scale = (radius or 1.0) / length
    return Coordinate4D(
        x=center.x + dx * scale,
        y=center.y + dy * scale,
        z=center.z + dz * scale,
        t_generation=position.t_generation,
        t_timestamp=position.t_timestamp,
        region=position.region,
        island=position.island,
    )


def epistemic_label(status, source, uncertainty=None):
    """Etykieta epistemiczna dołączana do rekordów pamięci i twierdzeń."""
    if status not in EPISTEMIC_STATUSES:
        status = EPISTEMIC_HYPOTHESIS
    label = {"status": status, "source": source}
    if uncertainty is not None:
        label["uncertainty"] = round_value(clamp_value(float(uncertainty), 0.0, 1.0))
    return label


__all__ = [
    "MODEL_NAME", "MODEL_VERSION", "MODEL_RELEASE", "PACKAGE_VERSION",
    "ARCHITECTURE_VERSION", "MODEL_DEFINITION", "FUNDAMENTAL_PRINCIPLE",
    "SCIENTIFIC_STATUS", "VERSION_PLAN", "VARIANT_C", "VARIANT_Q", "VARIANT_H",
    "IMPLEMENTED_VARIANT", "VARIANT_PLAN", "QUANTUM_STATUS", "ENTROPY_STATUS",
    "REAL_PLANCK_LENGTH_M", "REAL_PLANCK_TIME_S", "VIRTUAL_PLANCK_LENGTH_M",
    "VIRTUAL_PLANCK_TIME_GENERATIONS", "PLANCK_STEPS_PER_GENERATION",
    "VP_PER_METER", "WORLD_CELL_M", "WORLD_CELL_PLANCK_LENGTHS", "REGION_SIZE_M", "WORLD_SIZE_M",
    "PLANCK_STATUS", "PLANCK_LOD_LEVELS", "PLANCK_LOD_BY_NAME",
    "PLAYER_HEIGHT_M", "BUILDING_MIN_M", "BUILDING_MAX_M", "TREE_MIN_M", "TREE_MAX_M",
    "POI_MIN_M", "POI_MAX_M", "ISLAND_MIN_M", "ISLAND_MAX_M", "ISLAND_NOMINAL_M", "ISLAND_COUNT",
    "WORLD_WIDTH_M", "WORLD_PERIMETER_M", "WALK_SPEED_M_S", "WORLD_WALK_AROUND_SECONDS", "WORLD_WALK_AROUND_HOURS",
    "MACRO_FPS", "MACRO_FRAME_SECONDS", "DAY_SECONDS", "GENERATION_DAYS",
    "CORPSE_DECAY_MIN_MINUTES", "CORPSE_DECAY_MAX_MINUTES",
    "ATTO_TICKS_PER_MACRO_FRAME", "ATTO_TICKS_PER_SECOND", "ATTO_TICKS_PER_DAY",
    "ATTO_TICKS_PER_GENERATION", "ATTO_SLOTS_PER_GENERATION", "ATTO_STATUS",
    "SPATIAL_SCALE_LEVELS", "TIME_SCALE_LEVELS", "NEURAL_LOD_LEVELS",
    "VirtualPlanckScale", "VIRTUAL_PLANCK_SCALE", "virtual_planck_scale",
    "planck_lod_level", "meters_to_planck_lengths", "planck_lengths_to_meters",
    "generations_to_planck_steps", "planck_steps_to_generations",
    "meters_to_vp", "vp_to_meters", "meters_to_world_cells", "world_cells_to_meters",
    "meters_to_islands_nominal", "islands_nominal_to_meters", "convert_length",
    "spatial_scale_level_for_size", "macro_seconds_to_frames", "frames_to_macro_seconds",
    "macro_seconds_to_atto", "atto_to_macro_seconds", "generation_to_atto",
    "atto_to_generation_fraction", "game_time_to_t", "t_to_game_time", "game_scale",
    "quantize_value_to_planck_grid", "planck_grid_index", "quantize_coordinate4d",
    "spatial_vector", "spatial_distance_planck", "spatial_relation",
    "midpoint_4d", "interpolate_4d", "field_at_position", "nearest_position",
    "trajectory_4d", "temporal_grid_offsets",
    "TIMELINE_MAX_ENTRIES",
    "DECISION_LOG_MAX_ENTRIES", "ANALYSIS_LOG_MAX_ENTRIES",
    "EPISTEMIC_JOURNAL_MAX_ENTRIES", "EPISTEMIC_OBSERVED_FACT",
    "EPISTEMIC_PREDICTION", "EPISTEMIC_HYPOTHESIS", "EPISTEMIC_SIMULATION",
    "EPISTEMIC_COUNTERFACTUAL", "EPISTEMIC_STATUSES", "DEFAULT_CONTRACT",
    "REGION_FIELDS", "REGION_ALL_FIELDS", "REGION_CENTERS_M",
    "NEON_HOUSE_POSITION_M", "WORLD_HALF_SIZE_M", "REGION_ISLAND_FALLBACK",
    "ISLAND_DISPLAY_PL", "Coordinate4D", "TimeStepParameters",
    "merge_contract", "now_iso", "clamp_value", "round_value", "date_value",
    "timestamp_date", "region_display", "seismic_regions", "seismic_max",
    "island_of_region", "island_display", "region_position",
    "neon_house_position", "island_position", "temporal_coordinate",
    "coordinate_model", "spatial_distance", "transform_region_to_unit_sphere",
    "epistemic_label",
]
