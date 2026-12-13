#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
REPUTATION — model prawdy vs reputacji w rdzeniu NEON-a (Last Neon).

Zasada świata (wymóg Wiktora): rdzeń NEON-a zna PRAWDĘ o czynach gracza
(moralność w ``state["players"]``, progi Pure >= 30 / Guilty <= -30),
ale NPC znają tylko REPUTACJĘ — to, co widzieli świadkowie i co dotarło
do nich jako plotka. Gracz winny bez świadków może więc uchodzić
w regionie za czystego/neutralnego, dopóki plotka nie dotrze; gracz
czysty może z kolei ucierpieć, gdy plotka zniekształci jego czyny
(plotka o czynie negatywnym rośnie x1.15, o pozytywnym słabnie x0.9 —
ludzie chętniej powtarzają złe wieści).

Czas jest zmienną obliczeniową t jak w Q-BRAIN 4D (``qbrain4d.py``):
t liczymy w dniach unix (``timestamp / 86400``), a propagacja plotki
i zanikanie wkładów są funkcjami czasu zdarzeń, nie liczby kroków
symulacji. Widok reputacji można więc policzyć dla dowolnego ``now``
(przeszłość, teraźniejszość i projekcje przyszłości) bez mutowania
świata — funkcje widoku pracują na stanie tylko do odczytu.

Model liczbowy:

- Świadek osobisty (personal=True): wkład do regionu świadka
  ``waga_czynu * 2.2 * strength``, zanikanie ``exp(-wiek_dni / 90)``.
- Świadek z drugiej ręki (personal=False, „słyszał o czynie”):
  wkład ``waga * 1.3 * 0.6 * strength * zniekształcenie``,
  zanikanie ``exp(-wiek_dni / 30)``; nie tworzy nowej plotki.
- Plotka: powstaje przy każdym świadku osobistym (strength startowe
  0.6). Dociera do regionu pochodzenia po 0.25 dnia z wkładem
  ``waga * 1.3 * 0.6 * zniekształcenie``; do sąsiadów co +1 dzień
  na hop (arrival = 0.25 + hop * 1.0 dnia) ze strength mnożonym
  przez 0.55 na hop; maksymalnie 3 hopy. Zanikanie plotki
  ``exp(-wiek_od_dotarcia / 30)``. Zniekształcenie: czyn negatywny
  x1.15, pozytywny x0.9.
- Postrzegana moralność regionu (perceived morality):
  ``clamp(suma aktywnych wkładów w czasie t, -100, 100)``; ścieżka
  postrzegana (perceived path) tymi samymi progami co prawda:
  Pure >= 30, Guilty <= -30, inaczej Neutral.
- Pewność regionu (confidence): przy świadkach osobistych
  ``min(0.95, 0.25 + 0.15 * witnessed_deeds)``; przy samej plotce
  ``min(0.5, 0.15 + 0.1 * aktywne_plotki)``; bez informacji 0.0.
- Rozbieżność (divergence): region, w którym reputacja różni się
  od prawdy — inna ścieżka postrzegana niż prawdziwa LUB różnica
  moralności co najmniej 10 punktów (NPC „nie wiedzą” o winie,
  którą NEON już zapisał, nawet gdy obie ścieżki są Neutral).
- Nagroda za głowę (bounty): aktywna w regionie, gdy postrzegana
  moralność <= -60.

Moduł jest niezależny od warstwy HTTP (jak ``qbrain4d.py``). Stałe
wag czynów, progów i regionów muszą pozostać zgodne z
``neon_core_server.py`` i kodem UE5 (FateComponent, ELastNeonRegion).
"""

from __future__ import annotations

import copy
import math
import time
from datetime import datetime, timezone

MODEL_NAME = "NEON Reputation (prawda vs reputacja)"
MODEL_VERSION = 1
MODEL_DEFINITION = (
    "NEON zna prawdę o czynach; NPC znają tylko reputację budowaną "
    "przez świadków i plotki propagowane w czasie t (zmienna "
    "obliczeniowa Q-BRAIN 4D, dni unix)."
)

# Stałe zgodne z neon_core_server.py / UE5 — nie zmieniać bez kontraktu.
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
    # Czyny zabójstw i karier (wolność zabijania, karma, kontrakty):
    # wagi moralne zgodne z neon_core_server.py i UE5 FateComponent.
    "KilledInnocent": -25.0,
    "KilledInSelfDefense": -3.0,
    "KilledGuilty": 6.0,
    "KilledCreature": -1.0,
    "CapturedGuiltyAlive": 10.0,
    "KilledBountyTarget": 8.0,
    "PoisonedInnocent": -26.0,
}
FATE_PURE_THRESHOLD = 30.0
FATE_GUILTY_THRESHOLD = -30.0
MORALITY_MIN = -100.0
MORALITY_MAX = 100.0

REGION_ORDER = [
    "BielskoBiala", "Krakow", "Wroclaw", "Warszawa", "Gdansk", "Poznan",
    "Lodz", "Szczecin", "Lublin", "Katowice", "Bialystok", "Rzeszow",
    "Torun", "Bydgoszcz", "Opole", "Kielce", "Olsztyn",
    "GorzowWielkopolski", "ZielonaGora",
]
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

# Sąsiedztwa geograficzne 19 regionów (mapa Polski). Budowane z listy
# krawędzi, więc symetria jest zagwarantowana konstrukcyjnie:
# jeśli A sąsiaduje z B, to B sąsiaduje z A.
_REGION_EDGES = [
    ("BielskoBiala", "Krakow"),
    ("BielskoBiala", "Katowice"),
    ("Krakow", "Katowice"),
    ("Krakow", "Kielce"),
    ("Krakow", "Rzeszow"),
    ("Katowice", "Opole"),
    ("Katowice", "Kielce"),
    ("Katowice", "Lodz"),
    ("Opole", "Wroclaw"),
    ("Opole", "Lodz"),
    ("Wroclaw", "Poznan"),
    ("Wroclaw", "ZielonaGora"),
    ("Wroclaw", "Lodz"),
    ("ZielonaGora", "Poznan"),
    ("ZielonaGora", "GorzowWielkopolski"),
    ("GorzowWielkopolski", "Szczecin"),
    ("GorzowWielkopolski", "Poznan"),
    ("Szczecin", "Poznan"),
    ("Szczecin", "Gdansk"),
    ("Szczecin", "Bydgoszcz"),
    ("Poznan", "Bydgoszcz"),
    ("Poznan", "Torun"),
    ("Poznan", "Lodz"),
    ("Bydgoszcz", "Torun"),
    ("Bydgoszcz", "Gdansk"),
    ("Torun", "Gdansk"),
    ("Torun", "Olsztyn"),
    ("Torun", "Lodz"),
    ("Torun", "Warszawa"),
    ("Gdansk", "Olsztyn"),
    ("Olsztyn", "Warszawa"),
    ("Olsztyn", "Bialystok"),
    ("Bialystok", "Warszawa"),
    ("Bialystok", "Lublin"),
    ("Warszawa", "Lodz"),
    ("Warszawa", "Lublin"),
    ("Warszawa", "Kielce"),
    ("Lodz", "Kielce"),
    ("Kielce", "Lublin"),
    ("Kielce", "Rzeszow"),
    ("Lublin", "Rzeszow"),
]


def _build_neighbors():
    neighbors = {region: set() for region in REGION_ORDER}
    for left, right in _REGION_EDGES:
        neighbors[left].add(right)
        neighbors[right].add(left)
    order = {name: index for index, name in enumerate(REGION_ORDER)}
    return {
        region: sorted(values, key=lambda name: order.get(name, 999))
        for region, values in neighbors.items()
    }


REGION_NEIGHBORS = _build_neighbors()


def _build_distances():
    """Odległości hopowe BFS między regionami (do propagacji plotki)."""
    distances = {}
    for source in REGION_ORDER:
        dist = {source: 0}
        frontier = [source]
        while frontier:
            nxt = []
            for node in frontier:
                for neighbor in REGION_NEIGHBORS.get(node, []):
                    if neighbor not in dist:
                        dist[neighbor] = dist[node] + 1
                        nxt.append(neighbor)
            frontier = nxt
        distances[source] = dist
    return distances


REGION_DISTANCES = _build_distances()

# Archipelag: plotka płynie statkiem między wyspami wolniej niż idzie lądem.
try:
    import archipelago as _archipelago
    _REGION_ISLAND = dict(_archipelago.REGION_ISLAND)
    _BRIDGE_PAIRS = {frozenset((b["from_region"], b["to_region"])) for b in _archipelago.BRIDGES}
except Exception:  # pragma: no cover - archipelag zawsze obecny w rdzeniu
    _REGION_ISLAND = {}
    _BRIDGE_PAIRS = set()

RUMOR_HOP_DELAY_DAYS = 1.0
RUMOR_SEA_DELAY_DAYS = 2.2
RUMOR_BRIDGE_DELAY_DAYS = 1.2


def _edge_delay_days(a, b):
    if _REGION_ISLAND.get(a) and _REGION_ISLAND.get(a) == _REGION_ISLAND.get(b):
        return RUMOR_HOP_DELAY_DAYS
    if frozenset((a, b)) in _BRIDGE_PAIRS:
        return RUMOR_BRIDGE_DELAY_DAYS
    return RUMOR_SEA_DELAY_DAYS


def _build_rumor_paths():
    """Najszybsze czasy dotarcia plotki (Dijkstra): {src: {dst: (hop, days)}}."""
    import heapq
    paths = {}
    for source in REGION_ORDER:
        best = {source: (0, 0.0)}
        heap = [(0.0, 0, source)]
        while heap:
            days, hop, node = heapq.heappop(heap)
            if best.get(node) != (hop, days):
                continue
            for neighbor in REGION_NEIGHBORS.get(node, []):
                nhop = hop + 1
                ndays = days + _edge_delay_days(node, neighbor)
                current = best.get(neighbor)
                if current is None or ndays < current[1] or (ndays == current[1] and nhop < current[0]):
                    best[neighbor] = (nhop, ndays)
                    heapq.heappush(heap, (ndays, nhop, neighbor))
        paths[source] = best
    return paths


RUMOR_PATHS = _build_rumor_paths()

# Parametry modelu reputacji/plotki (patrz docstring modułu).
SECONDS_PER_DAY = 86400.0
PERSONAL_MULTIPLIER = 2.2
PERSONAL_DECAY_TAU_DAYS = 90.0
RUMOR_MULTIPLIER = 1.3
RUMOR_INITIAL_STRENGTH = 0.6
RUMOR_HOP_STRENGTH_FACTOR = 0.55
RUMOR_ORIGIN_DELAY_DAYS = 0.25
RUMOR_MAX_HOPS = 3
RUMOR_DECAY_TAU_DAYS = 30.0
RUMOR_DISTORTION_NEGATIVE = 1.15
RUMOR_DISTORTION_POSITIVE = 0.9
BOUNTY_THRESHOLD = -60.0
DIVERGENCE_MIN_GAP = 10.0
CONFIDENCE_BASE = 0.25
CONFIDENCE_PER_WITNESS = 0.15
CONFIDENCE_MAX_PERSONAL = 0.95
CONFIDENCE_MAX_RUMOR_ONLY = 0.5
RUMOR_ACTIVE_MIN_ABS = 0.1  # wkład plotki poniżej tego progu nie liczy się jako aktywny

WITNESS_LOG_MAX = 500
RUMORS_MAX = 500
CONTRIBUTIONS_MAX_PER_REGION = 500


# ---------------------------------------------------------------------------
# Czas: t w dniach unix (jak Q-BRAIN 4D — czas jako zmienna obliczeniowa)
# ---------------------------------------------------------------------------

def to_unix_seconds(timestamp):
    """Zamienia znacznik czasu na sekundy unix (float).

    Akceptuje: None (bieżący czas), liczbę (sekundy unix), napis ISO 8601
    (np. ``2026-12-13T09:00:00+01:00`` albo z ``Z``) oraz napis liczbowy.
    Przy nieparsowalnym wejściu podnosi ValueError.
    """
    if timestamp is None:
        return time.time()
    if isinstance(timestamp, bool):
        raise ValueError("znacznik czasu nie może być wartością logiczną")
    if isinstance(timestamp, (int, float)):
        return float(timestamp)
    if isinstance(timestamp, datetime):
        moment = timestamp
        if moment.tzinfo is None:
            moment = moment.replace(tzinfo=timezone.utc)
        return moment.timestamp()
    if isinstance(timestamp, str):
        text = timestamp.strip()
        if not text:
            raise ValueError("pusty znacznik czasu")
        try:
            return float(text)
        except ValueError:
            pass
        iso = text[:-1] + "+00:00" if text.endswith(("Z", "z")) else text
        try:
            moment = datetime.fromisoformat(iso)
        except ValueError as exc:
            raise ValueError(f"nieparsowalny znacznik czasu: {timestamp!r}") from exc
        if moment.tzinfo is None:
            moment = moment.replace(tzinfo=timezone.utc)
        return moment.timestamp()
    raise ValueError(f"nieobsługiwany typ znacznika czasu: {type(timestamp).__name__}")


def to_days(unix_seconds):
    """Czas obliczeniowy t w dniach unix."""
    return float(unix_seconds) / SECONDS_PER_DAY


def _iso_from_unix(unix_seconds):
    return datetime.fromtimestamp(float(unix_seconds), tz=timezone.utc).isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, float(value)))


def _round(value, digits=4):
    return round(float(value), digits)


def fate_path_for(morality):
    """Ścieżka losu: Pure >= 30, Guilty <= -30, inaczej Neutral."""
    if morality >= FATE_PURE_THRESHOLD:
        return "Pure"
    if morality <= FATE_GUILTY_THRESHOLD:
        return "Guilty"
    return "Neutral"


def _distortion(weight):
    return RUMOR_DISTORTION_NEGATIVE if weight < 0 else RUMOR_DISTORTION_POSITIVE


# ---------------------------------------------------------------------------
# Stan reputacji: migracja bez psucia istniejącego stanu
# ---------------------------------------------------------------------------

def _empty_region_state():
    return {"contributions": [], "witnessed_deeds": 0, "rumors_heard": 0}


def _empty_player_state():
    return {
        "regions": {region: _empty_region_state() for region in REGION_ORDER},
        "witness_log": [],
        "rumors": [],
    }


def _ensure_player(reputation, player):
    players = reputation.setdefault("players", {})
    entry = players.get(player)
    if not isinstance(entry, dict):
        entry = _empty_player_state()
        players[player] = entry
        return entry, True
    changed = False
    regions = entry.get("regions")
    if not isinstance(regions, dict):
        regions = {}
        entry["regions"] = regions
        changed = True
    for region in REGION_ORDER:
        region_state = regions.get(region)
        if not isinstance(region_state, dict):
            regions[region] = _empty_region_state()
            changed = True
            continue
        if not isinstance(region_state.get("contributions"), list):
            region_state["contributions"] = []
            changed = True
        if not isinstance(region_state.get("witnessed_deeds"), int):
            try:
                region_state["witnessed_deeds"] = int(region_state.get("witnessed_deeds", 0))
            except (TypeError, ValueError):
                region_state["witnessed_deeds"] = 0
            changed = True
        if not isinstance(region_state.get("rumors_heard"), int):
            try:
                region_state["rumors_heard"] = int(region_state.get("rumors_heard", 0))
            except (TypeError, ValueError):
                region_state["rumors_heard"] = 0
            changed = True
    if not isinstance(entry.get("witness_log"), list):
        entry["witness_log"] = []
        changed = True
    if not isinstance(entry.get("rumors"), list):
        entry["rumors"] = []
        changed = True
    return entry, changed


def ensure_reputation_state(state):
    """Dodaje/uzupełnia ``state["reputation"]``; zwraca True przy zmianie.

    Migracja jest zachowawcza: istniejące dane reputacji zostają,
    brakujące pola i regiony są uzupełniane pustymi strukturami,
    a gracze znani z ``state["players"]`` dostają pusty wpis reputacji
    (NEON zna ich prawdę, NPC jeszcze nic o nich nie wiedzą).
    """
    if not isinstance(state, dict):
        raise ValueError("stan nie jest obiektem")
    reputation = state.get("reputation")
    changed = False
    if not isinstance(reputation, dict):
        reputation = {"players": {}}
        state["reputation"] = reputation
        changed = True
    if not isinstance(reputation.get("players"), dict):
        reputation["players"] = {}
        changed = True
    for player in list(reputation["players"].keys()):
        _, player_changed = _ensure_player(reputation, player)
        changed = changed or player_changed
    for player in (state.get("players") or {}):
        if player not in reputation["players"]:
            _ensure_player(reputation, player)
            changed = True
    return changed


def _player_entry(state, player):
    ensure_reputation_state(state)
    entry, _ = _ensure_player(state["reputation"], player)
    return entry


# ---------------------------------------------------------------------------
# Obliczenia widoku regionu w czasie t (funkcje czyste na stanie)
# ---------------------------------------------------------------------------

def _contribution_value(contribution, t_days):
    """Wartość wkładu świadka w czasie t (zanikanie od czasu zdarzenia)."""
    age = t_days - float(contribution.get("t_days", t_days))
    if age < -1e-9:
        return 0.0
    age = max(age, 0.0)
    base = float(contribution.get("base_value", 0.0))
    tau = float(contribution.get("decay_tau_days", PERSONAL_DECAY_TAU_DAYS))
    return base * math.exp(-age / tau) if tau > 0 else base


def _rumor_arrival(rumor, region):
    """Plan dotarcia plotki do regionu: (arrival_t_days, hop, strength, base) lub None."""
    arrivals = rumor.get("arrivals") or {}
    plan = arrivals.get(region)
    if not isinstance(plan, dict):
        return None
    return plan


def _rumor_value(rumor, region, t_days):
    """Wartość wkładu plotki w regionie w czasie t; 0 przed dotarciem."""
    plan = _rumor_arrival(rumor, region)
    if plan is None:
        return 0.0
    arrival_t = float(plan.get("arrival_t_days", 0.0))
    if t_days < arrival_t - 1e-9:
        return 0.0
    base = float(plan.get("base_value", 0.0))
    return base * math.exp(-max(t_days - arrival_t, 0.0) / RUMOR_DECAY_TAU_DAYS)


def _region_view(player_entry, region, t_days):
    region_state = player_entry.get("regions", {}).get(region) or _empty_region_state()
    contributions = region_state.get("contributions", [])
    personal_total = 0.0
    hearsay_total = 0.0
    witnessed = 0
    for contribution in contributions:
        if not isinstance(contribution, dict):
            continue
        value = _contribution_value(contribution, t_days)
        if contribution.get("kind") == "hearsay":
            hearsay_total += value
        else:
            personal_total += value
            if float(contribution.get("t_days", t_days)) <= t_days + 1e-9:
                witnessed += 1
    rumor_total = 0.0
    rumors_heard = 0
    active_rumors = 0
    for rumor in player_entry.get("rumors", []):
        if not isinstance(rumor, dict):
            continue
        plan = _rumor_arrival(rumor, region)
        if plan is None:
            continue
        if t_days >= float(plan.get("arrival_t_days", 0.0)) - 1e-9:
            rumors_heard += 1
            value = _rumor_value(rumor, region, t_days)
            rumor_total += value
            if abs(value) >= RUMOR_ACTIVE_MIN_ABS:
                active_rumors += 1
    perceived = _clamp(personal_total + hearsay_total + rumor_total, MORALITY_MIN, MORALITY_MAX)
    if witnessed > 0:
        confidence = min(CONFIDENCE_MAX_PERSONAL, CONFIDENCE_BASE + CONFIDENCE_PER_WITNESS * witnessed)
    elif active_rumors > 0 or hearsay_total != 0.0:
        confidence = min(CONFIDENCE_MAX_RUMOR_ONLY, 0.15 + 0.1 * max(active_rumors, 1))
    else:
        confidence = 0.0
    return {
        "perceived_morality": _round(perceived),
        "perceived_path": fate_path_for(perceived),
        "confidence": _round(confidence),
        "witnessed_deeds": witnessed,
        "rumors_heard": rumors_heard,
        "active_rumors": active_rumors,
        "bounty": perceived <= BOUNTY_THRESHOLD,
        "_personal_total": _round(personal_total),
        "_rumor_total": _round(rumor_total + hearsay_total),
    }


def _public_region_view(view):
    return {key: value for key, value in view.items() if not key.startswith("_")}


# ---------------------------------------------------------------------------
# Zapis świadka i plotki
# ---------------------------------------------------------------------------

def _rumor_arrivals(origin_region, weight, created_t_days):
    """Plan propagacji plotki: dotarcie do regionów w zasięgu 3 hopów."""
    distortion = _distortion(weight)
    arrivals = {}
    for region, (hop, travel_days) in RUMOR_PATHS.get(origin_region, {}).items():
        if hop > RUMOR_MAX_HOPS:
            continue
        strength = RUMOR_INITIAL_STRENGTH * (RUMOR_HOP_STRENGTH_FACTOR ** hop)
        arrivals[region] = {
            "hop": hop,
            "travel_days": travel_days,
            "island_crossing": _REGION_ISLAND.get(region) != _REGION_ISLAND.get(origin_region),
            "arrival_t_days": float(created_t_days + RUMOR_ORIGIN_DELAY_DAYS + travel_days),
            "strength": _round(strength, 6),
            "base_value": _round(weight * RUMOR_MULTIPLIER * strength * distortion, 6),
        }
    return arrivals


def record_witness(state, player, deed, region, witness_id=None, witness_name=None,
                   personal=True, strength=1.0, timestamp=None):
    """Zapisuje świadka czynu i (dla świadka osobistego) tworzy plotkę.

    Zwraca widok regionu świadka po zmianie wraz z informacją o plotce
    i nagrodzie. Nie zmienia prawdziwej moralności gracza — prawdę
    zapisuje wyłącznie rejestracja czynu (POST /deed w serwerze).
    """
    if deed not in DEED_WEIGHTS:
        raise ValueError(f"nieznany czyn: {deed!r}")
    if region not in REGION_ORDER:
        raise ValueError(f"nieznany region: {region!r}")
    if not isinstance(personal, bool):
        raise ValueError("personal musi być wartością logiczną")
    if isinstance(strength, bool) or not isinstance(strength, (int, float)):
        raise ValueError("strength musi być liczbą 0..1")
    strength = _clamp(strength, 0.0, 1.0)
    unix_seconds = to_unix_seconds(timestamp)
    t_days = to_days(unix_seconds)
    weight = float(DEED_WEIGHTS[deed])

    entry = _player_entry(state, player)
    region_state = entry["regions"][region]
    witness_record = {
        "player": player,
        "deed": deed,
        "region": region,
        "witness_id": str(witness_id) if witness_id is not None else None,
        "witness_name": str(witness_name) if witness_name is not None else None,
        "personal": personal,
        "strength": _round(strength),
        "timestamp": _iso_from_unix(unix_seconds),
        "t_days": float(t_days),
    }
    entry["witness_log"].append(witness_record)
    entry["witness_log"] = entry["witness_log"][-WITNESS_LOG_MAX:]

    rumor = None
    if personal:
        base_value = weight * PERSONAL_MULTIPLIER * strength
        region_state["contributions"].append({
            "kind": "personal",
            "deed": deed,
            "deed_weight": weight,
            "strength": _round(strength),
            "base_value": _round(base_value, 6),
            "decay_tau_days": PERSONAL_DECAY_TAU_DAYS,
            "witness_id": witness_record["witness_id"],
            "witness_name": witness_record["witness_name"],
            "timestamp": witness_record["timestamp"],
            "t_days": float(t_days),
        })
        region_state["witnessed_deeds"] = int(region_state.get("witnessed_deeds", 0)) + 1
        rumor = {
            "deed": deed,
            "deed_weight": weight,
            "origin_region": region,
            "source_witness_id": witness_record["witness_id"],
            "source_witness_name": witness_record["witness_name"],
            "initial_strength": RUMOR_INITIAL_STRENGTH,
            "distortion": _distortion(weight),
            "created_at": witness_record["timestamp"],
            "created_t_days": float(t_days),
            "arrivals": _rumor_arrivals(region, weight, t_days),
        }
        entry["rumors"].append(rumor)
        entry["rumors"] = entry["rumors"][-RUMORS_MAX:]
    else:
        base_value = weight * RUMOR_MULTIPLIER * RUMOR_INITIAL_STRENGTH * strength * _distortion(weight)
        region_state["contributions"].append({
            "kind": "hearsay",
            "deed": deed,
            "deed_weight": weight,
            "strength": _round(strength),
            "base_value": _round(base_value, 6),
            "decay_tau_days": RUMOR_DECAY_TAU_DAYS,
            "witness_id": witness_record["witness_id"],
            "witness_name": witness_record["witness_name"],
            "timestamp": witness_record["timestamp"],
            "t_days": float(t_days),
        })
        region_state["rumors_heard"] = int(region_state.get("rumors_heard", 0)) + 1
    region_state["contributions"] = region_state["contributions"][-CONTRIBUTIONS_MAX_PER_REGION:]

    view = _region_view(entry, region, t_days)
    return {
        "ok": True,
        "player": player,
        "deed": deed,
        "region": region,
        "witness": witness_record,
        "perceived_morality": view["perceived_morality"],
        "perceived_path": view["perceived_path"],
        "confidence": view["confidence"],
        "witnessed_deeds": view["witnessed_deeds"],
        "active_rumors": view["active_rumors"],
        "rumor_created": rumor is not None,
        "rumor": copy.deepcopy(rumor),
        "bounty_active": view["bounty"],
        "timestamp": witness_record["timestamp"],
    }


# ---------------------------------------------------------------------------
# Widok reputacji: prawda NEON-a vs postrzeganie NPC
# ---------------------------------------------------------------------------

def reputation_view(state, player, region=None, now=None):
    """Widok reputacji gracza w czasie ``now`` (unix/ISO; domyślnie teraz).

    ``regions`` zawiera wszystkie regiony albo tylko wskazany ``region``;
    ``divergence`` i ``bounty`` liczone są dla zwracanych regionów
    (przy ``region=None`` dla całego świata).
    """
    if region is not None and region not in REGION_ORDER:
        raise ValueError(f"nieznany region: {region!r}")
    unix_seconds = to_unix_seconds(now)
    t_days = to_days(unix_seconds)
    ensure_reputation_state(state)
    entry = state["reputation"]["players"].get(player) or _empty_player_state()

    truth = (state.get("players") or {}).get(player) or {}
    try:
        true_morality = float(truth.get("morality", 0.0))
    except (TypeError, ValueError):
        true_morality = 0.0
    true_path = truth.get("fate_path") or fate_path_for(true_morality)

    region_names = [region] if region else list(REGION_ORDER)
    regions = {}
    divergence = []
    bounty_regions = []
    for name in region_names:
        view = _region_view(entry, name, t_days)
        regions[name] = _public_region_view(view)
        if view["perceived_path"] != true_path or abs(view["perceived_morality"] - true_morality) >= DIVERGENCE_MIN_GAP:
            divergence.append({
                "region": name,
                "region_pl": REGION_DISPLAY_PL.get(name, name),
                "true_path": true_path,
                "perceived_path": view["perceived_path"],
                "true_morality": _round(true_morality),
                "perceived_morality": view["perceived_morality"],
                "gap": _round(view["perceived_morality"] - true_morality),
            })
        if view["bounty"]:
            bounty_regions.append(name)
    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "player": player,
        "now": _iso_from_unix(unix_seconds),
        "t_days": float(t_days),
        "true_morality": _round(true_morality),
        "true_fate_path": true_path,
        "regions": regions,
        "divergence": divergence,
        "bounty": {"active": bool(bounty_regions), "regions": bounty_regions},
        "note": "NEON zna prawdę; NPC znają tylko reputację.",
    }


def admin_text(state, player=None, now=None):
    """Polski raport NEON-a: prawda vs reputacja (czat admina)."""
    unix_seconds = to_unix_seconds(now)
    t_days = to_days(unix_seconds)
    ensure_reputation_state(state)
    known = list((state.get("players") or {}).keys())
    for name in state["reputation"].get("players", {}):
        if name not in known:
            known.append(name)
    if player is not None:
        known = [player] if player in known or True else known
    lines = [
        "NEON — raport reputacji (prawda vs reputacja).",
        "Ja znam prawdę o czynach; NPC znają tylko to, co widzieli świadkowie "
        "i co dotarło do nich jako plotka. Czas t jest zmienną obliczeniową: "
        "plotka dociera do regionu pochodzenia po 0.25 dnia, do sąsiadów "
        "co +1 dzień na hop (maks. 3 hopy), a wkłady zanikają wykładniczo.",
    ]
    if not known:
        lines.append("Brak graczy w stanie świata — żadna reputacja jeszcze nie powstała.")
        return "\n".join(lines)
    for name in known:
        view = reputation_view(state, name, now=unix_seconds)
        lines.append(
            f"- {name}: prawda {view['true_morality']:.1f} ({view['true_fate_path']}).")
        notable = [
            (region_name, region_view)
            for region_name, region_view in view["regions"].items()
            if region_view["witnessed_deeds"] > 0 or region_view["active_rumors"] > 0
            or region_view["perceived_morality"] != 0.0
        ]
        if notable:
            for region_name, region_view in notable:
                display = REGION_DISPLAY_PL.get(region_name, region_name)
                bounty_text = "; NAGRODA aktywna" if region_view["bounty"] else ""
                lines.append(
                    f"  * {region_name} ({display}): NPC widzą "
                    f"{region_view['perceived_morality']:.1f} ({region_view['perceived_path']}), "
                    f"pewność {region_view['confidence']:.2f}, świadkowie "
                    f"{region_view['witnessed_deeds']}, aktywne plotki "
                    f"{region_view['active_rumors']}{bounty_text}.")
        else:
            lines.append("  * Żaden region nie ma jeszcze świadków ani plotek o tym graczu.")
        if view["divergence"]:
            divergent = ", ".join(
                f"{item['region']} (prawda {item['true_path']} {item['true_morality']:.0f}, "
                f"NPC {item['perceived_path']} {item['perceived_morality']:.0f})"
                for item in view["divergence"][:8])
            suffix = "…" if len(view["divergence"]) > 8 else ""
            lines.append(f"  * Rozbieżność prawda/reputacja: {divergent}{suffix}.")
        else:
            lines.append("  * Reputacja zgodna z prawdą we wszystkich regionach.")
        if view["bounty"]["active"]:
            lines.append(
                "  * Nagroda za głowę aktywna w: " + ", ".join(view["bounty"]["regions"]) + ".")
    return "\n".join(lines)
