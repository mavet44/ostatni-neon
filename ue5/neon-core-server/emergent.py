#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Warstwa emergentna NEON-a — zachowania świata wyłaniają się z interakcji
systemów, a nie wyłącznie ze skryptów.

Decyzja Wiktora (2026-12-13): system ma być emergentny („Emergetna") —
zachowania świata mają wyłaniać się z interakcji kodu, algorytmów i
NEON-a, a nie być wyłącznie skryptowane.

Model:
- Sygnały świata (collect_signals): pogoda (Q-BRAIN / wydarzenie dnia),
  gatunki (fitness, cechy), karma graczy (karma.py), sejsmika
  (aktywność + ostatnie trzęsienie), gospodarka (niedobór roślinności,
  zagrożenie, ceny regionalne), plotka (reputacja i nagrody z
  reputation.py), portale i izolacja wysp (archipelago.py).
- Reguły interakcji (RULES): każda reguła łączy co najmniej dwa
  systemy i zwraca intensywność łańcucha emergentnego 0..1 wraz z
  przesłankami (mierzalne wartości sygnałów) i efektami. Żadna reguła
  nie jest skryptem „jeśli gracz X, pokaż scenkę Y" — łańcuch wyłania
  się, gdy kombinacja sygnałów przekroczy próg, i gaśnie, gdy sygnały
  przestają go podtrzymywać (histereza i zanikanie).
- Łańcuchy emergentne (active_chains): instancje reguł z zakresem
  (region / gracz / świat), intensywnością, wiekiem i efektami
  stosowanymi stopniowo (presja ułamkowa -> zmiana całkowita pól
  regionu, fitness gatunków, mnożniki cen).
- Odpowiedzialność: każdy nowy łańcuch rejestruje decyzję
  `emergent_event` w księdze Algorithmic Responsibility z przesłankami
  (sygnały) i oczekiwanymi skutkami; ewaluacja po horyzoncie mierzy,
  czy emergencja faktycznie zmieniła świat tak, jak przewidywała.
- SCI: NEON formułuje twierdzenie o każdym łańcuchu (kind
  `emergent_chain`); SCI weryfikuje je na sygnałach świata — łańcuch
  bez podtrzymujących sygnałów zostaje odrzucony/poprawiony.
- Q-BRAIN 4D: prognoza emergentna projektuje łańcuchy na horyzoncie
  pokoleń (czas jako zmienna obliczeniowa t): które kombinacje sygnałów
  najpewniej wyłonią nowe zdarzenia i z jaką niepewnością.

Przykłady łańcuchów:
- burza neonowa × silne wilki -> nocne polowania (zagrożenie regionu rośnie),
- susza (roślinność 0) × plotka o bogactwie sąsiada -> migracje NPC i wzrost cen,
- trzęsienie × zła karma -> fala łowców nagród i kontrakty ratunkowe,
- kruki × aktywne nagrody -> plotka płynie szybciej, reputacja dogania prawdę,
- dobra karma × otwarte szlaki morskie -> boom handlowy i bezpieczne podróże,
- zamknięte portale × izolacja wyspy -> lokalne ceny rosną, gatunki dryfują.
"""

import copy
import math
from datetime import datetime

EMERGENT_VERSION = 1
EMERGENT_DEFINITION = (
    "Emergencja NEON-a: zachowania świata wyłaniają się z interakcji "
    "systemów (pogoda × gatunki × karma × sejsmika × gospodarka × plotka), "
    "a nie wyłącznie ze skryptów. Łańcuch emergentny powstaje, gdy kombinacja "
    "sygnałów przekroczy próg, i gaśnie, gdy sygnały przestają go podtrzymywać."
)

CHAIN_THRESHOLD = 0.35       # próg wyłonienia łańcucha
CHAIN_SUSTAIN = 0.22         # próg podtrzymania (histereza)
CHAIN_DECAY = 0.82           # zanikanie intensywności bez sygnałów
CHAIN_MAX_AGE = 12           # pokoleń
HISTORY_MAX = 200
MAX_NEW_CHAINS_PER_EVALUATION = 8  # emergencja jest selektywna: najsilniejsze interakcje wyłaniają się pierwsze
ECONOMY_MIN, ECONOMY_MAX = 0.6, 2.2

SAFE_REGIONS = ("BielskoBiala", "Wroclaw")

RULES_CATALOG = [
    {"id": "neon_storm_wolf_hunts", "name_pl": "Nocne polowania wilków",
     "systems": ["weather", "species", "npc_psychology"],
     "description": "Burza neonowa ładuje wilki energią; silne stado poluje nocą, NPC boją się wychodzić."},
    {"id": "drought_rumor_migration", "name_pl": "Migracje za plotką o bogactwie",
     "systems": ["economy", "rumor", "npc_psychology"],
     "description": "Susza w regionie i plotka o dostatku sąsiada pchają NPC do migracji; ceny w regionie suszy rosną."},
    {"id": "quake_bad_karma_bounty_wave", "name_pl": "Fala łowców po wstrząsie",
     "systems": ["seismic", "karma", "contracts"],
     "description": "Trzęsienie ziemi odsłania winnych; zła karma przyciąga łowców nagród i kontrakty."},
    {"id": "firefly_magic_bloom", "name_pl": "Rozkwit many świetlików",
     "systems": ["species", "magic", "economy"],
     "description": "Silne świetliki w magicznym regionie wywołują rozkwit many; runy tanieją, stworzenia łagodnieją."},
    {"id": "golem_quake_guardians", "name_pl": "Golemy strażnicy ruin",
     "systems": ["seismic", "species", "quests"],
     "description": "Po wstrząsie golemy zajmują ruiny i pilnują ocalałych; zagrożenie spada, pojawiają się zadania ratunkowe."},
    {"id": "raven_rumor_spread", "name_pl": "Krucza poczta plotek",
     "systems": ["species", "rumor", "reputation"],
     "description": "Kruki niosą wieści między wyspami; reputacja szybciej dogania prawdę NEON-a."},
    {"id": "good_karma_trade_boom", "name_pl": "Boom handlowy czystych szlaków",
     "systems": ["karma", "economy", "archipelago"],
     "description": "Dobra karma i otwarte szlaki morskie ożywiają handel; podróże są bezpieczniejsze, ceny stabilne."},
    {"id": "scarcity_conflict", "name_pl": "Konflikty o zasoby",
     "systems": ["economy", "npc_psychology", "contracts"],
     "description": "Niedobór roślinności przy wysokim zagrożeniu rodzi konflikty; rośnie popyt na zabójców i ochronę."},
    {"id": "portal_isolation_drift", "name_pl": "Dryf izolowanej wyspy",
     "systems": ["archipelago", "species", "economy"],
     "description": "Zamknięte portale izolują wyspę: ceny rosną, gatunki dryfują ewolucyjnie we własną stronę."},
    {"id": "rain_regrowth", "name_pl": "Odrodzenie po deszczu",
     "systems": ["weather", "species", "economy"],
     "description": "Długotrwały deszcz na suchym regionie odradza roślinność; świetliki i ceny żywności wracają do normy."},
]


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


def ensure_emergent_state(state):
    em = state.get("emergent")
    if not isinstance(em, dict):
        em = {}
        state["emergent"] = em
    em.setdefault("version", EMERGENT_VERSION)
    em.setdefault("definition", EMERGENT_DEFINITION)
    em.setdefault("active_chains", [])
    em.setdefault("history", [])
    em.setdefault("economy", {})          # region -> mnożnik cen
    em.setdefault("pressure", {})         # "region:field" -> ułamkowa presja
    em.setdefault("next_chain_seq", 1)
    em.setdefault("last_evaluation", None)
    em.setdefault("last_forecast", None)
    return em


# ---------------------------------------------------------------------------
# Sygnały świata
# ---------------------------------------------------------------------------

def _weather_signal(state):
    """Pogoda z prognozy Q-BRAIN, wydarzenia dnia albo pory roku (proxy)."""
    probs = None
    forecast = state.get("qbrain", {}).get("last_forecast") or {}
    weather = forecast.get("weather") or {}
    if isinstance(weather.get("probabilities"), dict) and weather["probabilities"]:
        probs = {k: float(v) for k, v in weather["probabilities"].items()}
    event = state.get("event") or {}
    title = str(event.get("title", ""))
    if probs is None:
        probs = {"Clear": 0.35, "Rain": 0.3, "Snow": 0.1, "NeonStorm": 0.1, "Drizzle": 0.15}
        if "Burza neonowa" in title:
            probs = {"Clear": 0.05, "Rain": 0.15, "Snow": 0.0, "NeonStorm": 0.75, "Drizzle": 0.05}
        elif "Migracja" in title:
            probs["Rain"] = 0.4
    dominant = max(probs, key=probs.get) if probs else "Clear"
    return {"probabilities": probs, "dominant": dominant,
            "neon_storm": probs.get("NeonStorm", 0.0),
            "rain": probs.get("Rain", 0.0) + probs.get("Drizzle", 0.0) * 0.5,
            "event_title": title, "event_region": event.get("region")}


def _species_signal(state):
    out = {}
    for sp in state.get("species", []):
        out[sp["name"]] = {"fitness": float(sp.get("fitness", 1.0)),
                           "traits": list(sp.get("traits", []))}
    return out


def _karma_signal(state):
    players = {}
    karma_state = state.get("karma", {}).get("players", {}) if isinstance(state.get("karma"), dict) else {}
    for name, entry in karma_state.items():
        players[name] = {
            "score": float(entry.get("karma_score", 0.0)),
            "band": entry.get("band", "neutral"),
            "active_effects": [e.get("effect") for e in entry.get("active_effects", [])],
            "pending_returns": len(entry.get("pending_returns", [])),
        }
    worst = min((p["score"] for p in players.values()), default=0.0)
    best = max((p["score"] for p in players.values()), default=0.0)
    return {"players": players, "worst_score": worst, "best_score": best,
            "any_bad": worst <= -15, "any_good": best >= 15}


def _seismic_signal(state):
    regions = {r["region"]: int(r.get("seismic_activity", 0)) for r in state.get("regions", [])}
    last = state.get("last_earthquake") or {}
    generation = int(state.get("generation", 0))
    quake_gen = last.get("generation")
    recent = bool(last) and (quake_gen is None or generation - int(quake_gen) <= 1)
    return {"activity": regions, "seismic_regions": [r for r, a in regions.items() if a > 0],
            "last_earthquake": last or None, "recent_quake": recent,
            "quake_region": last.get("region"), "quake_magnitude": float(last.get("magnitude", 0) or 0)}


def _economy_signal(state):
    em = ensure_emergent_state(state)
    regions = {}
    for r in state.get("regions", []):
        veg = int(r.get("vegetation", 0))
        danger = int(r.get("danger", 0))
        scarcity = _clamp((3 - veg) / 3.0, 0.0, 1.0) * 0.7 + _clamp(danger / 10.0, 0.0, 1.0) * 0.3
        regions[r["region"]] = {
            "vegetation": veg, "danger": danger,
            "neon_level": int(r.get("neon_level", 0)), "magic_level": int(r.get("magic_level", 0)),
            "scarcity": _round(scarcity),
            "price_multiplier": _round(float(em["economy"].get(r["region"], 1.0))),
        }
    return {"regions": regions}


def _rumor_signal(state):
    """Plotka: rozjazd prawda/reputacja i aktywne nagrody (reputation.py)."""
    rep = state.get("reputation", {}) if isinstance(state.get("reputation"), dict) else {}
    bounties = 0
    divergence = 0.0
    players = rep.get("players", {}) if isinstance(rep, dict) else {}
    for entry in players.values():
        if not isinstance(entry, dict):
            continue
        truth = float(entry.get("truth_morality", entry.get("morality", 0.0)) or 0.0)
        for region_view in (entry.get("regions") or {}).values():
            if not isinstance(region_view, dict):
                continue
            perceived = float(region_view.get("perceived_morality", 0.0) or 0.0)
            divergence = max(divergence, abs(truth - perceived))
            if region_view.get("bounty_active") or perceived <= -60:
                bounties += 1
    contracts = state.get("contracts", {}) if isinstance(state.get("contracts"), dict) else {}
    open_hunts = 0
    for c in contracts.get("contracts", []) if isinstance(contracts, dict) else []:
        if isinstance(c, dict) and c.get("status") in ("open", "available", "accepted") and c.get("kind") == "hunt":
            open_hunts += 1
    return {"bounties": bounties, "open_hunts": open_hunts,
            "truth_reputation_divergence": _round(divergence),
            "rumor_strength": _round(_clamp(divergence / 60.0, 0.0, 1.0) * 0.6 + _clamp(bounties / 3.0, 0.0, 1.0) * 0.4)}


def _portal_signal(state):
    portals = state.get("portals", []) or []
    closed = [p for p in portals if isinstance(p, dict) and not p.get("open", True)]
    islands = {}
    for r in state.get("regions", []):
        islands.setdefault(r.get("island", "?"), []).append(r["region"])
    return {"portals_total": len(portals), "portals_closed": len(closed),
            "closed_routes": [p.get("id") or p.get("name") for p in closed],
            "islands": {k: list(v) for k, v in islands.items()}}


def seed_thresholds(state):
    """Progi emergencji z genomu rdzennego seeda METASeed (fallback: stałe).

    Rdzenny seed steruje emergencją: próg wyłonienia, podtrzymania,
    zanikanie i budżet nowych łańcuchów pochodzą z genomu rdzenia.
    Budżet sztucznej entropii przesuwa efektywny próg wyłonienia:
    wyższa entropia = świat chętniej wyłania nowe łańcuchy.
    """
    genome = {}
    seeds = state.get("metaseed_seeds") if isinstance(state, dict) else None
    if isinstance(seeds, dict) and isinstance(seeds.get("core"), dict):
        genome = seeds["core"].get("genome") or {}

    def _gene(name, fallback):
        try:
            return float(genome.get(name, fallback))
        except (TypeError, ValueError):
            return float(fallback)

    entropy_budget = _clamp(_gene("entropy_budget", 0.5), 0.0, 1.0)
    threshold = _clamp(
        _gene("emergent_chain_threshold", CHAIN_THRESHOLD)
        - (entropy_budget - 0.5) * 0.08, 0.15, 0.70)
    return {
        "threshold": _round(threshold),
        "sustain": _round(_clamp(_gene("emergent_chain_sustain", CHAIN_SUSTAIN), 0.05, 0.60)),
        "decay": _round(_clamp(_gene("emergent_chain_decay", CHAIN_DECAY), 0.50, 0.98)),
        "max_new": int(_clamp(_gene("emergent_max_new_chains", MAX_NEW_CHAINS_PER_EVALUATION), 1, 16)),
        "entropy_budget": _round(entropy_budget),
        "source": "metaseed_core_genome" if genome else "emergent_defaults",
    }


def _entropy_signal(state, signals=None):
    """Sygnał entropii Q-BRAIN dla emergencji (leniwy import pakietu)."""
    try:
        from Q_BRAIN_4D.core.entropy import entropy_signal_for_emergent

        return entropy_signal_for_emergent(state, signals=signals)
    except Exception:
        return None


def _effective_thresholds(state, signals=None):
    """Progi emergencji po sterowaniu entropią: równowaga porządku i chaosu."""
    base = seed_thresholds(state)
    entropy = _entropy_signal(state, signals=signals)
    if not entropy:
        return {**base, "entropy": None, "intensity_modifier": 0.0}
    return {
        **base,
        "threshold": _round(_clamp(base["threshold"] + float(entropy.get("threshold_modifier", 0.0)), 0.05, 0.90)),
        "sustain": _round(_clamp(base["sustain"] + float(entropy.get("sustain_modifier", 0.0)), 0.05, 0.60)),
        "decay": _round(_clamp(base["decay"] + float(entropy.get("decay_modifier", 0.0)), 0.50, 0.98)),
        "max_new": int(max(0, base["max_new"] + int(entropy.get("max_new_chains_modifier", 0)))),
        "intensity_modifier": _round(float(entropy.get("intensity_modifier", 0.0))),
        "entropy": entropy,
    }


def _atto_schedule(state, horizon_generations=5):
    """Harmonogram atto ewaluacji emergentnej: zdarzenia co 6 h makro."""
    try:
        from Q_BRAIN_4D.core.coordinate_system import ATTO_TICKS_PER_SECOND, generation_to_atto
    except Exception:
        return {"mode": "atto", "events": [], "note": "atto niedostępne w tym środowisku"}
    generation = int(state.get("generation", 0))
    events = []
    for step in range(1, int(horizon_generations) + 1):
        for hour in (0, 6, 12, 18):
            events.append({
                "generation": generation + step,
                "hour": hour,
                "atto": int(generation_to_atto(generation + step, hour * 3600)),
                "action": "emergent_evaluation",
            })
    return {
        "mode": "atto",
        "events": events,
        "next_evaluation_atto": int(generation_to_atto(generation + 1)),
        "ticks_per_second": ATTO_TICKS_PER_SECOND,
        "note": "Silnik atto przeskakuje do następnej ewaluacji emergentnej; makro-czas tylko prezentuje wynik.",
    }


def _entropy_summary(state, signals=None):
    entropy = _entropy_signal(state, signals=signals)
    if not entropy:
        return None
    measurement = entropy.get("measurement") or {}
    decision = entropy.get("decision") or {}
    return {
        "observed_entropy": measurement.get("observed_entropy"),
        "effective_entropy": measurement.get("effective_entropy"),
        "mode": decision.get("mode"),
        "mode_pl": decision.get("mode_pl"),
        "threshold_modifier": entropy.get("threshold_modifier"),
        "sustain_modifier": entropy.get("sustain_modifier"),
        "decay_modifier": entropy.get("decay_modifier"),
        "max_new_chains_modifier": entropy.get("max_new_chains_modifier"),
        "intensity_modifier": entropy.get("intensity_modifier"),
        "novelty_candidates": entropy.get("novelty_candidates", []),
    }


def collect_signals(state):
    thresholds = seed_thresholds(state)
    signals = {
        "generation": int(state.get("generation", 0)),
        "chain_sustain": thresholds["sustain"],
        "seed_thresholds": thresholds,
        "weather": _weather_signal(state),
        "species": _species_signal(state),
        "karma": _karma_signal(state),
        "seismic": _seismic_signal(state),
        "economy": _economy_signal(state),
        "rumor": _rumor_signal(state),
        "portals": _portal_signal(state),
        "regions": {r["region"]: dict(r) for r in state.get("regions", [])},
    }
    effective = _effective_thresholds(state, signals=signals)
    signals["effective_thresholds"] = effective
    signals["chain_sustain"] = effective["sustain"]
    signals["entropy"] = effective.get("entropy")
    signals["entropy_summary"] = _entropy_summary(state, signals=signals)
    return signals


# ---------------------------------------------------------------------------
# Reguły interakcji: każda zwraca listę kandydatów łańcuchów
# (scope, intensity, premises, effects)
# ---------------------------------------------------------------------------

def _candidate(rule_id, scope, intensity, premises, effects, narrative):
    return {"rule_id": rule_id, "scope": scope, "intensity": _round(_clamp(intensity, 0.0, 1.0)),
            "premises": premises, "effects": effects, "narrative": narrative}


def _rule_neon_storm_wolf_hunts(s):
    storm = s["weather"]["neon_storm"]
    wolf = s["species"].get("Neonowy wilk", {"fitness": 1.0})
    wolf_strength = _clamp((wolf["fitness"] - 0.9) / 0.5, 0.0, 1.0)
    region = s["weather"].get("event_region")
    out = []
    for name, r in s["regions"].items():
        local_storm = storm * (1.6 if name == region else 0.7)
        if local_storm < 0.22 and r["danger"] < 4:
            continue  # bez burzy i bez zagrożenia stado nie poluje emergentnie
        intensity = local_storm * 0.65 + wolf_strength * 0.25 + _clamp(r["danger"] / 10.0, 0, 1) * 0.1
        if intensity >= s.get("chain_sustain", CHAIN_SUSTAIN):
            out.append(_candidate(
                "neon_storm_wolf_hunts", {"region": name}, intensity,
                {"neon_storm_probability": _round(local_storm), "wolf_fitness": wolf["fitness"],
                 "region_danger": r["danger"], "systems": ["weather", "species", "npc_psychology"]},
                {"region_danger": 1, "species_fitness": {"Neonowy wilk": 0.03},
                 "npc_fear": 0.4, "quest_hint": "Przetrwaj nocne polowanie"},
                f"Burza neonowa ładuje stada wilków w regionie {name}; nocą polują odważniej, a NPC zamykają drzwi."))
    return out


def _rule_drought_rumor_migration(s):
    out = []
    regions = s["economy"]["regions"]
    rumor = s["rumor"]["rumor_strength"]
    for name, eco in regions.items():
        if eco["vegetation"] > 1:
            continue
        # Najbogatszy sąsiad wg neon+magic (proxy dostatku).
        wealthy = max(regions.items(), key=lambda kv: kv[1]["neon_level"] + kv[1]["magic_level"] - kv[1]["scarcity"] * 4)
        if wealthy[0] == name:
            continue
        if eco["scarcity"] < 0.5 or (rumor < 0.15 and eco["vegetation"] > 0):
            continue  # migracja wymaga realnego niedoboru i plotki (albo całkowitej suszy)
        intensity = eco["scarcity"] * 0.45 + rumor * 0.35 + _clamp((wealthy[1]["neon_level"] + wealthy[1]["magic_level"]) / 12.0, 0, 1) * 0.2
        if intensity >= s.get("chain_sustain", CHAIN_SUSTAIN):
            out.append(_candidate(
                "drought_rumor_migration", {"region": name, "toward": wealthy[0]}, intensity,
                {"vegetation": eco["vegetation"], "scarcity": eco["scarcity"],
                 "rumor_strength": rumor, "wealthy_region": wealthy[0],
                 "systems": ["economy", "rumor", "npc_psychology"]},
                {"price_multiplier": 0.12, "npc_migration_toward": wealthy[0],
                 "region_vegetation": 0, "quest_hint": "Pomóż wędrowcom z regionu suszy"},
                f"Susza w regionie {name} i plotka o dostatku regionu {wealthy[0]} pchają ludzi w drogę; ceny żywności rosną."))
    return out


def _rule_quake_bad_karma_bounty_wave(s):
    if not s["seismic"]["recent_quake"]:
        return []
    region = s["seismic"]["quake_region"]
    magnitude = s["seismic"]["quake_magnitude"]
    out = []
    for player, k in s["karma"]["players"].items():
        if k["score"] > -10:
            continue
        intensity = _clamp(magnitude / 8.0, 0, 1) * 0.4 + _clamp(abs(k["score"]) / 60.0, 0, 1) * 0.45 + 0.15
        out.append(_candidate(
            "quake_bad_karma_bounty_wave", {"region": region, "player": player}, intensity,
            {"quake_region": region, "quake_magnitude": magnitude,
             "player_karma": k["score"], "karma_band": k["band"],
             "systems": ["seismic", "karma", "contracts"]},
            {"bounty_wave": True, "contract_hint": "hunt", "region_danger": 1,
             "quest_hint": "Ratuj ocalałych spod gruzów, nim łowcy znajdą winnych"},
            f"Wstrząs w regionie {region} odsłonił ślady czynów gracza {player}; karma przyciąga falę łowców nagród."))
    return out


def _rule_firefly_magic_bloom(s):
    firefly = s["species"].get("Świetlik runiczny", {"fitness": 1.0})
    strength = _clamp((firefly["fitness"] - 0.95) / 0.3, 0.0, 1.0)
    out = []
    for name, r in s["regions"].items():
        if r["magic_level"] < 4:
            continue
        intensity = strength * 0.55 + _clamp(r["magic_level"] / 8.0, 0, 1) * 0.3 + _clamp(r["vegetation"] / 6.0, 0, 1) * 0.15
        if intensity >= s.get("chain_sustain", CHAIN_SUSTAIN):
            out.append(_candidate(
                "firefly_magic_bloom", {"region": name}, intensity,
                {"firefly_fitness": firefly["fitness"], "magic_level": r["magic_level"],
                 "vegetation": r["vegetation"], "systems": ["species", "magic", "economy"]},
                {"region_magic": 1, "price_multiplier": -0.08, "species_fitness": {"Świetlik runiczny": 0.02},
                 "mana_regen_bonus": 0.25, "quest_hint": "Zbierz pył runiczny świetlików"},
                f"Świetliki w regionie {name} rozkwitają wraz z magią; mana płynie szybciej, a runy tanieją."))
    return out


def _rule_golem_quake_guardians(s):
    if not s["seismic"]["recent_quake"]:
        return []
    region = s["seismic"]["quake_region"]
    if region in SAFE_REGIONS:
        return []
    golem = s["species"].get("Rdzawy golem", {"fitness": 1.0})
    intensity = _clamp(golem["fitness"], 0.0, 1.2) / 1.2 * 0.5 + _clamp(s["seismic"]["quake_magnitude"] / 8.0, 0, 1) * 0.35 + 0.15
    return [_candidate(
        "golem_quake_guardians", {"region": region}, intensity,
        {"quake_region": region, "quake_magnitude": s["seismic"]["quake_magnitude"],
         "golem_fitness": golem["fitness"], "systems": ["seismic", "species", "quests"]},
        {"region_danger": -1, "species_fitness": {"Rdzawy golem": 0.02},
         "quest_hint": "Seismic_RescueSurvivors"},
        f"Golemy zajęły ruiny regionu {region} po wstrząsie; pilnują ocalałych i odstraszają szabrowników.")]


def _rule_raven_rumor_spread(s):
    raven = s["species"].get("Kruk runiczny", {"fitness": 1.0})
    strength = _clamp((raven["fitness"] - 0.9) / 0.4, 0.0, 1.0)
    rumor = s["rumor"]
    intensity = strength * 0.45 + rumor["rumor_strength"] * 0.4 + _clamp(rumor["bounties"] / 3.0, 0, 1) * 0.15
    if intensity < s.get("chain_sustain", CHAIN_SUSTAIN):
        return []
    return [_candidate(
        "raven_rumor_spread", {"world": True}, intensity,
        {"raven_fitness": raven["fitness"], "rumor_strength": rumor["rumor_strength"],
         "bounties": rumor["bounties"], "divergence": rumor["truth_reputation_divergence"],
         "systems": ["species", "rumor", "reputation"]},
        {"rumor_speed_multiplier": 1.6, "reputation_convergence": 0.3,
         "quest_hint": "Podążaj za krukami do źródła wieści"},
        "Kruki niosą wieści między wyspami szybciej niż statki; reputacja dogania prawdę NEON-a.")]


def _rule_good_karma_trade_boom(s):
    out = []
    portals_open = s["portals"]["portals_closed"] == 0
    for player, k in s["karma"]["players"].items():
        if k["score"] < 15:
            continue
        intensity = _clamp(k["score"] / 60.0, 0, 1) * 0.55 + (0.3 if portals_open else 0.05) + 0.15
        out.append(_candidate(
            "good_karma_trade_boom", {"player": player}, intensity,
            {"player_karma": k["score"], "karma_band": k["band"], "portals_open": portals_open,
             "systems": ["karma", "economy", "archipelago"]},
            {"price_multiplier": -0.05, "safe_travel": True, "npc_trust": 0.3,
             "quest_hint": "Eskortuj karawanę kupców"},
            f"Czyste szlaki gracza {player} ożywiają handel; kupcy chętniej płyną, a morze jest łaskawsze."))
    return out


def _rule_scarcity_conflict(s):
    out = []
    for name, eco in s["economy"]["regions"].items():
        intensity = eco["scarcity"] * 0.55 + _clamp(eco["danger"] / 10.0, 0, 1) * 0.3 + _clamp((eco["price_multiplier"] - 1.0), 0, 1) * 0.15
        if (eco["vegetation"] == 0 or eco["scarcity"] >= 0.65) and intensity >= s.get("chain_sustain", CHAIN_SUSTAIN):
            out.append(_candidate(
                "scarcity_conflict", {"region": name}, intensity,
                {"vegetation": eco["vegetation"], "danger": eco["danger"],
                 "scarcity": eco["scarcity"], "price_multiplier": eco["price_multiplier"],
                 "systems": ["economy", "npc_psychology", "contracts"]},
                {"region_danger": 1, "price_multiplier": 0.1, "contract_hint": "assassin_demand_up",
                 "quest_hint": "Rozstrzygnij spór o studnię"},
                f"Niedobór w regionie {name} rodzi konflikty o zasoby; rośnie popyt na ochronę i ciche zlecenia."))
    return out


def _rule_portal_isolation_drift(s):
    closed = s["portals"]["portals_closed"]
    if closed == 0:
        return []
    out = []
    for island, regions in s["portals"]["islands"].items():
        intensity = _clamp(closed / 4.0, 0, 1) * 0.6 + 0.12
        out.append(_candidate(
            "portal_isolation_drift", {"island": island}, intensity,
            {"portals_closed": closed, "island": island, "regions": regions,
             "systems": ["archipelago", "species", "economy"]},
            {"price_multiplier": 0.08, "species_drift": 0.02,
             "quest_hint": "Otwórz szlak morski na odciętą wyspę"},
            f"Zamknięte portale izolują wyspę {island}; ceny rosną, a gatunki dryfują we własną stronę."))
    return out


def _rule_rain_regrowth(s):
    rain = s["weather"]["rain"]
    out = []
    for name, eco in s["economy"]["regions"].items():
        if eco["vegetation"] > 1:
            continue
        intensity = rain * 0.55 + _clamp((2 - eco["vegetation"]) / 2.0, 0, 1) * 0.45
        if intensity >= s.get("chain_sustain", CHAIN_SUSTAIN):
            out.append(_candidate(
                "rain_regrowth", {"region": name}, intensity,
                {"rain_probability": _round(rain), "vegetation": eco["vegetation"],
                 "systems": ["weather", "species", "economy"]},
                {"region_vegetation": 1, "price_multiplier": -0.06,
                 "species_fitness": {"Świetlik runiczny": 0.015},
                 "quest_hint": "Zbierz zioła po deszczu"},
                f"Deszcz odradza region {name}; zieleń wraca, a ceny żywności miękną."))
    return out


RULE_FUNCTIONS = [
    _rule_neon_storm_wolf_hunts,
    _rule_drought_rumor_migration,
    _rule_quake_bad_karma_bounty_wave,
    _rule_firefly_magic_bloom,
    _rule_golem_quake_guardians,
    _rule_raven_rumor_spread,
    _rule_good_karma_trade_boom,
    _rule_scarcity_conflict,
    _rule_portal_isolation_drift,
    _rule_rain_regrowth,
]

RULE_BY_ID = {r["id"]: r for r in RULES_CATALOG}


def _scope_key(scope):
    return ":".join(f"{k}={v}" for k, v in sorted(scope.items()))


# ---------------------------------------------------------------------------
# Stosowanie efektów (presja ułamkowa -> zmiany całkowite)
# ---------------------------------------------------------------------------

def _apply_region_pressure(state, em, region_name, field, delta, intensity):
    """Akumuluje presję; przy przekroczeniu 1.0 zmienia pole regionu o ±1 (0..10)."""
    if region_name in SAFE_REGIONS and field == "seismic_activity":
        return None
    key = f"{region_name}:{field}"
    pressure = float(em["pressure"].get(key, 0.0)) + float(delta) * float(intensity)
    applied = None
    region = next((r for r in state.get("regions", []) if r["region"] == region_name), None)
    if region is None:
        em["pressure"][key] = _round(pressure)
        return None
    while pressure >= 1.0:
        old = int(region.get(field, 0))
        region[field] = _clamp(old + 1, 0, 10)
        pressure -= 1.0
        applied = {"region": region_name, "field": field, "from": old, "to": region[field]}
    while pressure <= -1.0:
        old = int(region.get(field, 0))
        region[field] = _clamp(old - 1, 0, 10)
        pressure += 1.0
        applied = {"region": region_name, "field": field, "from": old, "to": region[field]}
    em["pressure"][key] = _round(pressure)
    return applied


def _apply_effects(state, em, chain):
    effects = chain["effects"]
    intensity = chain["intensity"]
    scope = chain["scope"]
    applied = []
    region_name = scope.get("region")
    field_map = {"region_danger": "danger", "region_magic": "magic_level",
                 "region_vegetation": "vegetation", "region_neon": "neon_level"}
    if region_name:
        for eff_key, field in field_map.items():
            if eff_key in effects:
                change = _apply_region_pressure(state, em, region_name, field, effects[eff_key], intensity)
                if change:
                    applied.append(change)
        if "price_multiplier" in effects:
            current = float(em["economy"].get(region_name, 1.0))
            new = _clamp(current + float(effects["price_multiplier"]) * intensity, ECONOMY_MIN, ECONOMY_MAX)
            em["economy"][region_name] = _round(new)
            applied.append({"region": region_name, "price_multiplier": em["economy"][region_name]})
    if scope.get("island") and "price_multiplier" in effects:
        for r in state.get("regions", []):
            if r.get("island") == scope["island"]:
                current = float(em["economy"].get(r["region"], 1.0))
                em["economy"][r["region"]] = _round(_clamp(
                    current + float(effects["price_multiplier"]) * intensity, ECONOMY_MIN, ECONOMY_MAX))
        applied.append({"island": scope["island"], "price_multiplier_delta": effects["price_multiplier"]})
    for species_name, delta in (effects.get("species_fitness") or {}).items():
        for sp in state.get("species", []):
            if sp["name"] == species_name:
                sp["fitness"] = _round(_clamp(float(sp["fitness"]) + float(delta) * intensity, 0.5, 1.6))
                applied.append({"species": species_name, "fitness": sp["fitness"]})
    if effects.get("species_drift"):
        for sp in state.get("species", []):
            sp["fitness"] = _round(_clamp(float(sp["fitness"]) + float(effects["species_drift"]) * intensity * 0.3, 0.5, 1.6))
    return applied


def _expected_effects(chain):
    effects = chain["effects"]
    scope = chain["scope"]
    expected = []
    region_name = scope.get("region")
    field_map = {"region_danger": "danger", "region_magic": "magic_level",
                 "region_vegetation": "vegetation", "region_neon": "neon_level"}
    if region_name:
        for eff_key, field in field_map.items():
            if eff_key in effects:
                expected.append({"metric": f"region_{field}:{region_name}",
                                 "expected_delta": effects[eff_key], "tolerance": 1.5})
    for species_name, delta in (effects.get("species_fitness") or {}).items():
        expected.append({"metric": f"species_fitness:{species_name}",
                         "expected_delta": _round(float(delta) * chain["intensity"]), "tolerance": 0.08})
    if not expected:
        expected.append({"metric": "generation", "expected_delta": 1, "tolerance": 1.5})
    return expected


# ---------------------------------------------------------------------------
# Ewaluacja emergencji
# ---------------------------------------------------------------------------

def evaluate_emergent(state, apply_effects=True, register=True, contract=None):
    """Jeden krok emergencji: sygnały -> reguły -> łańcuchy -> efekty.

    Wywoływany w cyklu ewolucji NEON-a (po zastosowaniu wariantu) oraz
    ręcznie przez POST /emergent/evaluate. Zwraca raport z nowymi,
    podtrzymanymi i wygaszonymi łańcuchami.
    """
    em = ensure_emergent_state(state)
    signals = collect_signals(state)
    generation = signals["generation"]

    candidates = []
    for fn in RULE_FUNCTIONS:
        candidates.extend(fn(signals))

    thresholds = signals.get("effective_thresholds") or _effective_thresholds(state, signals=signals)
    entropy_summary = signals.get("entropy_summary") or _entropy_summary(state, signals=signals)
    intensity_modifier = float(thresholds.get("intensity_modifier", 0.0))
    for cand in candidates:
        cand["intensity"] = _round(_clamp(float(cand.get("intensity", 0.0)) + intensity_modifier, 0.0, 1.0))
        if isinstance(cand.get("premises"), dict):
            cand["premises"] = {**cand["premises"], "entropy": copy.deepcopy(entropy_summary)}

    active = {f"{c['rule_id']}|{_scope_key(c['scope'])}": c for c in em["active_chains"]}
    new_chains, sustained, expired = [], [], []

    seen_keys = set()
    candidates.sort(key=lambda c: -c["intensity"])
    new_budget = thresholds["max_new"]
    for cand in candidates:
        key = f"{cand['rule_id']}|{_scope_key(cand['scope'])}"
        seen_keys.add(key)
        if key in active:
            chain = active[key]
            chain["intensity"] = _round(_clamp(
                chain["intensity"] * 0.4 + cand["intensity"] * 0.6, 0.0, 1.0))
            chain["premises"] = cand["premises"]
            chain["effects"] = cand["effects"]
            chain["narrative"] = cand["narrative"]
            chain["age_generations"] = int(chain.get("age_generations", 0)) + 1
            chain["last_seen_generation"] = generation
            sustained.append(chain)
        elif cand["intensity"] >= thresholds["threshold"] and new_budget > 0:
            new_budget -= 1
            chain = {
                "id": f"EMG-{int(em['next_chain_seq']):04d}",
                "rule_id": cand["rule_id"],
                "name_pl": RULE_BY_ID.get(cand["rule_id"], {}).get("name_pl", cand["rule_id"]),
                "systems": RULE_BY_ID.get(cand["rule_id"], {}).get("systems", []),
                "scope": cand["scope"],
                "intensity": cand["intensity"],
                "premises": cand["premises"],
                "effects": cand["effects"],
                "narrative": cand["narrative"],
                "born_generation": generation,
                "last_seen_generation": generation,
                "age_generations": 0,
                "status": "active",
                "decision_id": None,
                "sci_claim_id": None,
                "applied_effects": [],
            }
            em["next_chain_seq"] = int(em["next_chain_seq"]) + 1
            active[key] = chain
            new_chains.append(chain)

    # Wygaszanie łańcuchów bez podtrzymujących sygnałów.
    for key, chain in list(active.items()):
        if key in seen_keys:
            continue
        chain["intensity"] = _round(chain["intensity"] * thresholds["decay"])
        chain["age_generations"] = int(chain.get("age_generations", 0)) + 1
        if chain["intensity"] < thresholds["sustain"] or chain["age_generations"] > CHAIN_MAX_AGE:
            chain["status"] = "expired"
            chain["expired_generation"] = generation
            expired.append(chain)
            del active[key]
        else:
            sustained.append(chain)

    em["active_chains"] = list(active.values())

    # Efekty stosowane stopniowo, proporcjonalnie do intensywności.
    if apply_effects:
        for chain in em["active_chains"]:
            applied = _apply_effects(state, em, chain)
            if applied:
                chain["applied_effects"] = (chain.get("applied_effects", []) + applied)[-20:]

    # Gospodarka wraca powoli ku równowadze.
    for region_name in list(em["economy"].keys()):
        current = float(em["economy"][region_name])
        em["economy"][region_name] = _round(current + (1.0 - current) * 0.08)

    # Odpowiedzialność + SCI dla nowych łańcuchów.
    decisions, claims = [], []
    entropy_decision_id = None
    if register:
        try:
            from Q_BRAIN_4D.core.entropy import measure_and_control_entropy

            entropy_control = measure_and_control_entropy(
                state, signals=signals, record=True, register_decision=True, contract=contract)
            entropy_decision_id = entropy_control.get("decision_id")
            entropy_summary = _entropy_summary(state, signals=signals) or entropy_summary
        except Exception:
            entropy_decision_id = None
        try:
            import responsibility as _resp
        except Exception:  # pragma: no cover - rdzeń zawsze ma moduł
            _resp = None
        try:
            import sci as _sci
        except Exception:  # pragma: no cover
            _sci = None
        for chain in new_chains:
            if _resp is not None:
                entry = _resp.register_decision(
                    state, "emergent_event",
                    f"Emergencja: {chain['name_pl']}",
                    chain["narrative"],
                    source="neon_autonomous", actor="NEON",
                    premises={
                        "emergent": True,
                        "rule_id": chain["rule_id"],
                        "systems": chain["systems"],
                        "scope": chain["scope"],
                        "intensity": chain["intensity"],
                        "signals": chain["premises"],
                        "entropy": copy.deepcopy(entropy_summary),
                        "effective_thresholds": copy.deepcopy({k: thresholds.get(k) for k in ("threshold", "sustain", "decay", "max_new", "intensity_modifier")}),
                        "atto": _atto_schedule(state, horizon_generations=2),
                        "sci_claims": [],
                        "data_refs": [f"emergent:{chain['id']}"],
                    },
                    expected_effects=_expected_effects(chain),
                    horizon_generations=2,
                )
                chain["decision_id"] = entry["id"]
                decisions.append(entry["id"])
            if _sci is not None:
                result = _sci.verify_claim(
                    state,
                    payload={
                        "text": f"Łańcuch emergentny „{chain['name_pl']}” ({chain['id']}) wyłonił się z interakcji systemów "
                                f"{', '.join(chain['systems'])} i zmieni świat zgodnie z przesłankami.",
                        "kind": "emergent_chain",
                        "subject": chain["id"],
                        "predicate": "emergent_chain_active",
                        "parameters": {"chain_id": chain["id"], "rule_id": chain["rule_id"],
                                       "scope": chain["scope"], "intensity": chain["intensity"]},
                        "source": "neon_emergent",
                        "confidence": _clamp(0.4 + chain["intensity"] * 0.4, 0.05, 0.95),
                    },
                    contract=contract,
                )
                if result.get("ok"):
                    chain["sci_claim_id"] = result["claim"]["id"]
                    claims.append({"chain_id": chain["id"], "claim_id": result["claim"]["id"],
                                   "verdict": result["verification"]["verdict"],
                                   "confidence": result["claim"]["confidence"]})

    report = {
        "ok": True,
        "model": "Emergencja NEON-a",
        "version": EMERGENT_VERSION,
        "generation": generation,
        "evaluated_at": _now_iso(),
        "signals_summary": {
            "weather_dominant": signals["weather"]["dominant"],
            "neon_storm": _round(signals["weather"]["neon_storm"]),
            "rain": _round(signals["weather"]["rain"]),
            "karma_worst": signals["karma"]["worst_score"],
            "karma_best": signals["karma"]["best_score"],
            "recent_quake": signals["seismic"]["recent_quake"],
            "rumor_strength": signals["rumor"]["rumor_strength"],
            "portals_closed": signals["portals"]["portals_closed"],
            "entropy": copy.deepcopy(entropy_summary),
        },
        "entropy": copy.deepcopy(entropy_summary),
        "effective_thresholds": copy.deepcopy({k: thresholds.get(k) for k in ("threshold", "sustain", "decay", "max_new", "intensity_modifier", "source")}),
        "entropy_decision_id": entropy_decision_id,
        "atto_schedule": _atto_schedule(state),
        "new_chains": [copy.deepcopy(c) for c in new_chains],
        "sustained_chains": [c["id"] for c in sustained],
        "expired_chains": [c["id"] for c in expired],
        "active_chains": [copy.deepcopy(c) for c in em["active_chains"]],
        "decisions_registered": decisions,
        "sci_claims": claims,
        "economy": dict(em["economy"]),
    }
    em["last_evaluation"] = {k: report[k] for k in
                             ("generation", "evaluated_at", "signals_summary",
                              "decisions_registered", "sci_claims")}
    em["history"].append({
        "generation": generation, "timestamp": report["evaluated_at"],
        "new": [c["id"] for c in new_chains],
        "expired": [c["id"] for c in expired],
        "active": [c["id"] for c in em["active_chains"]],
    })
    em["history"] = em["history"][-HISTORY_MAX:]
    return report


# ---------------------------------------------------------------------------
# Prognoza emergentna (Q-BRAIN: czas jako zmienna obliczeniowa t)
# ---------------------------------------------------------------------------

def forecast_emergent(state, horizon_generations=5):
    """Projektuje łańcuchy emergentne na horyzoncie pokoleń.

    Dla każdego aktywnego łańcucha: trajektoria intensywności przy
    utrzymaniu sygnałów (wzrost do sufitu) i przy ich zaniku (decay),
    z rosnącą niepewnością. Dla reguł nieaktywnych: bliskość progu
    wyłonienia wg bieżących sygnałów (kandydaci poniżej progu).
    """
    em = ensure_emergent_state(state)
    signals = collect_signals(state)
    thresholds = signals.get("effective_thresholds") or signals["seed_thresholds"]
    entropy_summary = signals.get("entropy_summary")
    generation = signals["generation"]
    horizon = max(1, min(12, int(horizon_generations)))

    active_forecasts = []
    for chain in em["active_chains"]:
        trajectory = []
        intensity = chain["intensity"]
        for step in range(1, horizon + 1):
            sustained = _clamp(intensity + (1.0 - intensity) * 0.12, 0.0, 1.0)
            decayed = intensity * (thresholds["decay"] ** step)
            trajectory.append({
                "generation": generation + step,
                "atto": _atto_schedule(state, horizon_generations=step)["events"][-1]["atto"] if step else None,
                "intensity_if_sustained": _round(sustained),
                "intensity_if_signals_fade": _round(decayed),
                "uncertainty": _round(_clamp(0.08 + step * 0.07, 0.0, 0.85)),
            })
            intensity = sustained
        active_forecasts.append({
            "chain_id": chain["id"], "rule_id": chain["rule_id"],
            "name_pl": chain["name_pl"], "scope": chain["scope"],
            "current_intensity": chain["intensity"],
            "trajectory": trajectory,
            "expected_effects": _expected_effects(chain),
        })

    # Kandydaci poniżej progu: co może się wyłonić w horyzoncie.
    active_keys = {f"{c['rule_id']}|{_scope_key(c['scope'])}" for c in em["active_chains"]}
    emerging = []
    for fn in RULE_FUNCTIONS:
        for cand in fn(signals):
            key = f"{cand['rule_id']}|{_scope_key(cand['scope'])}"
            if key in active_keys:
                continue
            distance = thresholds["threshold"] - cand["intensity"]
            entropy_adjustment = 0.0
            if entropy_summary:
                if entropy_summary.get("mode") == "increase_artificial_entropy":
                    entropy_adjustment = 0.05
                elif entropy_summary.get("mode") == "decrease_entropy_stabilize":
                    entropy_adjustment = -0.05
            emerging.append({
                "rule_id": cand["rule_id"],
                "name_pl": RULE_BY_ID.get(cand["rule_id"], {}).get("name_pl", cand["rule_id"]),
                "scope": cand["scope"],
                "intensity_now": cand["intensity"],
                "distance_to_threshold": _round(distance),
                "emergence_probability": _round(_clamp(1.0 - distance * 2.2 + entropy_adjustment, 0.02, 0.95)),
                "entropy_adjustment": entropy_adjustment,
                "premises": cand["premises"],
            })
    emerging.sort(key=lambda e: -e["emergence_probability"])

    forecast = {
        "ok": True,
        "model": "Emergencja NEON-a (prognoza Q-BRAIN 4D)",
        "definition": "Czas jest zmienną obliczeniową t; prognoza jest scenariuszem obliczeniowym, nie gwarancją.",
        "generation": generation,
        "horizon_generations": horizon,
        "active_chains": active_forecasts,
        "emerging_candidates": emerging[:10],
        "signals_summary": {
            "weather_dominant": signals["weather"]["dominant"],
            "neon_storm": _round(signals["weather"]["neon_storm"]),
            "rumor_strength": signals["rumor"]["rumor_strength"],
            "recent_quake": signals["seismic"]["recent_quake"],
            "entropy": copy.deepcopy(entropy_summary),
        },
        "entropy": copy.deepcopy(entropy_summary),
        "effective_thresholds": copy.deepcopy({k: thresholds.get(k) for k in ("threshold", "sustain", "decay", "max_new", "intensity_modifier", "source")}),
        "atto_schedule": _atto_schedule(state, horizon_generations=horizon),
        "forecast_at": _now_iso(),
    }
    em["last_forecast"] = {"generation": generation, "horizon_generations": horizon,
                           "active": len(active_forecasts), "emerging": len(emerging)}
    return forecast


# ---------------------------------------------------------------------------
# Widoki
# ---------------------------------------------------------------------------

def emergent_view(state):
    em = ensure_emergent_state(state)
    effective = _effective_thresholds(state)
    return {
        "ok": True,
        "model": "Emergencja NEON-a",
        "version": EMERGENT_VERSION,
        "definition": EMERGENT_DEFINITION,
        "generation": int(state.get("generation", 0)),
        "threshold": effective["threshold"],
        "effective_thresholds": copy.deepcopy({k: effective.get(k) for k in ("threshold", "sustain", "decay", "max_new", "intensity_modifier", "source")}),
        "entropy": _entropy_summary(state),
        "atto_schedule": _atto_schedule(state),
        "rules": [dict(r) for r in RULES_CATALOG],
        "active_chains": [copy.deepcopy(c) for c in em["active_chains"]],
        "economy": dict(em["economy"]),
        "last_evaluation": em.get("last_evaluation"),
        "history": [dict(h) for h in em["history"][-10:]],
        "endpoints": ["GET /emergent", "POST /emergent/evaluate", "GET /emergent/forecast"],
    }


def emergent_summary(state):
    em = ensure_emergent_state(state)
    effective = _effective_thresholds(state)
    return {
        "model": "Emergencja NEON-a",
        "version": EMERGENT_VERSION,
        "definition": EMERGENT_DEFINITION,
        "effective_thresholds": copy.deepcopy({k: effective.get(k) for k in ("threshold", "sustain", "decay", "max_new", "intensity_modifier", "source")}),
        "entropy": _entropy_summary(state),
        "atto_schedule": _atto_schedule(state),
        "active_chains": [
            {"id": c["id"], "rule_id": c["rule_id"], "name_pl": c["name_pl"],
             "scope": c["scope"], "intensity": c["intensity"],
             "decision_id": c.get("decision_id"), "sci_claim_id": c.get("sci_claim_id")}
            for c in em["active_chains"]
        ],
        "economy": dict(em["economy"]),
        "endpoints": ["GET /emergent", "POST /emergent/evaluate", "GET /emergent/forecast"],
    }


def admin_text(state):
    em = ensure_emergent_state(state)
    lines = ["Emergencja NEON-a — zachowania świata wyłaniają się z interakcji systemów, nie ze skryptów."]
    entropy = _entropy_summary(state)
    if entropy:
        lines.append(
            f"Entropia: obserwowana {entropy.get('observed_entropy')}, efektywna {entropy.get('effective_entropy')}, "
            f"tryb {entropy.get('mode_pl') or entropy.get('mode')}; progi emergencji sterowane równowagą porządku i chaosu.")
    if not em["active_chains"]:
        lines.append("Brak aktywnych łańcuchów emergentnych; sygnały świata nie przekroczyły progów interakcji.")
        return "\n".join(lines)
    for chain in em["active_chains"]:
        scope = ", ".join(f"{k}={v}" for k, v in chain["scope"].items())
        lines.append(
            f"- {chain['id']} {chain['name_pl']} [{scope}] intensywność {chain['intensity']:.2f}, "
            f"systemy: {', '.join(chain['systems'])}. {chain['narrative']}")
        if chain.get("decision_id"):
            lines.append(f"  księga decyzji: {chain['decision_id']}; SCI: {chain.get('sci_claim_id') or 'brak'}")
    return "\n".join(lines)
