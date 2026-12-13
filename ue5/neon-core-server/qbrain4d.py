#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Q-BRAIN 4D — przestrzenny model obliczeniowy 3D/4D NEON-a.

Definicja Wiktora:
    „Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D.
    Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne
    istnienie dodatkowego wymiaru przestrzennego.”

Model reprezentuje świat jako przestrzeń 3D powiązaną z osią czasu t:
pamięć wcześniejszych stanów, bieżący stan oraz symulowane warianty
przyszłości. „4D” oznacza tutaj 3D + czas jako zmienną obliczeniową;
moduł nie twierdzi, że istnieje dodatkowy fizyczny wymiar przestrzenny.

Moduł jest niezależny od warstwy HTTP serwera NEON-a. Funkcje projekcji
i symulacji czynów pracują na kopiach stanu i nie mutują świata gry.
"""

from __future__ import annotations

import copy
import math
import random
from datetime import date, datetime, timedelta

MODEL_NAME = "Q-BRAIN 4D"
MODEL_VERSION = 1
MODEL_DEFINITION = (
    "Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D. "
    "Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne "
    "istnienie dodatkowego wymiaru przestrzennego."
)

TIMELINE_MAX_ENTRIES = 240
DECISION_LOG_MAX_ENTRIES = 80
ANALYSIS_LOG_MAX_ENTRIES = 80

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

EVENT_POOL = [
    ("Burza neonowa", "Neonowe wyładowania rozświetlają ruiny. Stworzenia są niespokojne."),
    ("Przebudzenie run", "Runy pulsują magią. Świetliki krążą nad ruinami."),
    ("Migracja stworzeń", "Stada przemieszczają się w stronę cieplejszych ruin i neonowych schronień."),
    ("Anomalia magiczna", "Magia gęstnieje w powietrzu. Zaklęcia są silniejsze, ale mniej stabilne."),
    ("Cisza po upadku", "Spokojny dzień. Dobry czas na zbieranie i budowę."),
]
try:
    import archipelago as _archipelago
except Exception:  # pragma: no cover
    _archipelago = None

TRAIT_POOL = [
    "odporność na mróz",
    "cichy krok",
    "kamuflaż neonowy",
    "świetlista aura",
    "szybka regeneracja",
    "wrażliwość na magię",
]
NEW_SPECIES_POOL = ["Kruk runiczny", "Neonowy jeleń", "Rdzawy pająk", "Mglisty upiór"]
REGION_FIELDS = ("neon_level", "magic_level", "danger", "vegetation")
MONTH_BASE_TEMPERATURE = [-2.0, 0.0, 4.0, 9.0, 14.0, 17.0, 19.0, 19.0, 14.0, 9.0, 4.0, 0.0]
REGION_TEMPERATURE_CORRECTION = {
    "BielskoBiala": -1.5,
    "Rzeszow": -1.0,
    "Kielce": -0.5,
    "Bialystok": -1.5,
    "Olsztyn": -1.0,
    "Lublin": -0.5,
    "Wroclaw": 1.0,
    "ZielonaGora": 1.0,
    "Szczecin": 0.5,
    "Poznan": 0.5,
    "Warszawa": 0.5,
    "Gdansk": 0.5,
    "Katowice": 0.5,
}


def _contract(contract=None):
    merged = copy.deepcopy(DEFAULT_CONTRACT)
    if contract:
        for key, value in contract.items():
            merged[key] = copy.deepcopy(value)
    return merged


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


def _date_value(value):
    if isinstance(value, date) and not isinstance(value, datetime):
        return value
    if isinstance(value, datetime):
        return value.date()
    return datetime.now().date()


def _timestamp_date(timestamp):
    if not isinstance(timestamp, str) or not timestamp:
        return None
    return timestamp[:10]


def _region_display(region, contract):
    return contract["region_display_pl"].get(region, region)


def _seismic_regions(regions):
    return [r for r in regions if int(r.get("seismic_activity", 0)) > 0]


def _seismic_max(region_count):
    return max(1, region_count // 3)


def calculate_metrics(species, regions, region_change_total=0):
    """Metryki stanu przestrzennego w jednym punkcie czasu t."""
    fitness_values = [float(s.get("fitness", 1.0)) for s in species] or [1.0]
    mean_fitness = sum(fitness_values) / len(fitness_values)
    min_fitness = min(fitness_values)
    max_fitness = max(fitness_values)
    leader_gap = max_fitness - mean_fitness
    weak_species = [s for s in species if float(s.get("fitness", 1.0)) < 0.7]
    critical_species = [s for s in species if float(s.get("fitness", 1.0)) < 0.45]
    unique_traits = {trait for s in species for trait in s.get("traits", [])}
    diversity = _clamp(len(species) / 8.0 + len(unique_traits) / 24.0, 0.0, 1.25)

    def avg(field):
        return sum(float(r.get(field, 0)) for r in regions) / max(1, len(regions))

    avg_neon = avg("neon_level")
    avg_magic = avg("magic_level")
    avg_danger = avg("danger")
    avg_vegetation = avg("vegetation")
    high_danger = [r for r in regions if int(r.get("danger", 0)) >= 7]
    seismic = _seismic_regions(regions)
    if seismic:
        seismic_home_risk = sum(
            (int(r.get("seismic_activity", 0)) / 10.0)
            * (0.45 + int(r.get("danger", 0)) / 25.0 + (10 - int(r.get("vegetation", 0))) / 40.0)
            for r in seismic
        ) / len(seismic)
    else:
        seismic_home_risk = 0.0
    seismic_home_risk = _clamp(seismic_home_risk, 0.0, 1.0)
    change_instability = _clamp(region_change_total / max(1, len(regions) * 4), 0.0, 1.0)
    instability = _clamp(change_instability * 0.62 + (len(high_danger) / max(1, len(regions))) * 0.38, 0.0, 1.0)
    extinction_risk = _clamp((0.7 - min_fitness) / 0.4, 0.0, 1.0)
    if critical_species:
        extinction_risk = max(extinction_risk, 0.82)
    leader_risk = _clamp((leader_gap - 0.25) / 0.55, 0.0, 1.0)
    risk = _clamp(
        extinction_risk * 0.34
        + instability * 0.24
        + seismic_home_risk * 0.20
        + leader_risk * 0.12
        + (avg_danger / 10.0) * 0.10,
        0.0,
        1.0,
    )
    utility = (
        mean_fitness * 1.7
        + min_fitness * 1.4
        + diversity * 0.45
        - len(weak_species) * 0.55
        - leader_gap * 0.65
        - avg_danger * 0.10
        - seismic_home_risk * 0.80
        - instability * 0.90
        + avg_magic * 0.025
        + avg_vegetation * 0.02
    )
    leader = max(species, key=lambda s: float(s.get("fitness", 1.0))) if species else None
    weakest = min(species, key=lambda s: float(s.get("fitness", 1.0))) if species else None
    return {
        "mean_fitness": _round(mean_fitness),
        "min_fitness": _round(min_fitness),
        "max_fitness": _round(max_fitness),
        "leader": leader.get("name") if leader else None,
        "leader_gap": _round(leader_gap),
        "weakest_species": weakest.get("name") if weakest else None,
        "weak_species_count": len(weak_species),
        "critical_species_count": len(critical_species),
        "species_count": len(species),
        "diversity": _round(diversity),
        "avg_neon_level": _round(avg_neon),
        "avg_magic_level": _round(avg_magic),
        "avg_danger": _round(avg_danger),
        "avg_vegetation": _round(avg_vegetation),
        "high_danger_region_count": len(high_danger),
        "seismic_region_count": len(seismic),
        "seismic_home_risk": _round(seismic_home_risk),
        "instability": _round(instability),
        "extinction_risk": _round(extinction_risk),
        "leader_risk": _round(leader_risk),
        "risk": _round(risk),
        "utility": _round(utility),
    }


def snapshot_world(state, reason="snapshot", timestamp=None):
    """Pełny snapshot przestrzeni 3D w bieżącym czasie obliczeniowym t."""
    timestamp = timestamp or _now_iso()
    species = copy.deepcopy(state.get("species", []))
    regions = copy.deepcopy(state.get("regions", []))
    return {
        "kind": "snapshot",
        "complete": True,
        "reason": reason,
        "t": {
            "generation": int(state.get("generation", 0)),
            "timestamp": timestamp,
            "date": _timestamp_date(timestamp),
        },
        "space": {
            "species": species,
            "regions": regions,
            "event": copy.deepcopy(state.get("event")),
            "portals": copy.deepcopy(state.get("portals", [])),
            "seismic_regions": [r["region"] for r in _seismic_regions(regions)],
            "archipelago": {
                "islands": {i["id"]: list(i["regions"]) for i in (_archipelago.ISLANDS if _archipelago else [])},
                "region_island": dict(_archipelago.REGION_ISLAND) if _archipelago else {},
                "migration_rule": "lądowe: morze/most/portal; latające: lot nad morzem",
            },
        },
        "metrics": calculate_metrics(species, regions),
    }


def _historical_timeline_entries(state):
    entries = []
    for index, entry in enumerate(state.get("log", [])):
        if not isinstance(entry, dict):
            continue
        timestamp = entry.get("timestamp")
        entries.append({
            "kind": "historical_log",
            "complete": False,
            "source_index": index,
            "t": {
                "generation": entry.get("generation", 0),
                "timestamp": timestamp,
                "date": entry.get("date") or _timestamp_date(timestamp),
            },
            "event": entry.get("event"),
            "region": entry.get("region"),
            "chosen_variant": entry.get("chosen_variant"),
            "note": entry.get("note", ""),
        })
    return entries


def _snapshot_signature(snapshot):
    metrics = snapshot.get("metrics", {})
    return (
        snapshot.get("t", {}).get("generation"),
        metrics.get("mean_fitness"),
        metrics.get("min_fitness"),
        metrics.get("avg_danger"),
        tuple(snapshot.get("space", {}).get("seismic_regions", [])),
    )


def ensure_qbrain_state(state, contract=None, timestamp=None):
    """Dodaje/uzupełnia pamięć Q-BRAIN w stanie NEON-a. Zwraca True przy zmianie."""
    contract = _contract(contract)
    timestamp = timestamp or _now_iso()
    changed = False
    qbrain = state.get("qbrain")
    if not isinstance(qbrain, dict):
        qbrain = {}
        state["qbrain"] = qbrain
        changed = True

    defaults = {
        "model": MODEL_NAME,
        "version": MODEL_VERSION,
        "definition": MODEL_DEFINITION,
        "coordinate_model": {
            "space": "3D",
            "time": "zmienna obliczeniowa t",
            "physical_extra_spatial_dimension_claim": False,
            "interpretation": "3D + czas jako zmienna obliczeniowa, nie dodatkowy wymiar przestrzenny",
        },
        "timeline": [],
        "last_projection": None,
        "last_forecast": None,
        "last_deed_simulation": None,
        "decision_log": [],
        "analysis_log": [],
    }
    for key, value in defaults.items():
        if key not in qbrain:
            qbrain[key] = copy.deepcopy(value)
            changed = True

    if qbrain.get("definition") != MODEL_DEFINITION:
        qbrain["definition"] = MODEL_DEFINITION
        changed = True

    if not qbrain.get("timeline"):
        qbrain["timeline"] = _historical_timeline_entries(state)
        qbrain["timeline"].append(snapshot_world(state, "qbrain_initialized", timestamp))
        changed = True
    else:
        # Uzupełnij brakujące wpisy historyczne bez duplikowania snapshotów.
        existing_history = {
            (e.get("source_index"), e.get("t", {}).get("generation"), e.get("note"))
            for e in qbrain["timeline"] if e.get("kind") == "historical_log"
        }
        for entry in _historical_timeline_entries(state):
            key = (entry.get("source_index"), entry.get("t", {}).get("generation"), entry.get("note"))
            if key not in existing_history:
                qbrain["timeline"].append(entry)
                changed = True

    qbrain["timeline"] = _sort_timeline(qbrain["timeline"])[-TIMELINE_MAX_ENTRIES:]
    return changed


def _sort_timeline(entries):
    def key(item):
        index, entry = item
        t = entry.get("t", {}) if isinstance(entry, dict) else {}
        generation = t.get("generation")
        try:
            generation = int(generation)
        except (TypeError, ValueError):
            generation = 0
        complete_rank = 1 if entry.get("complete") else 0
        return (generation, complete_rank, t.get("timestamp") or "", index)

    return [entry for _, entry in sorted(enumerate(entries), key=key)]


def record_snapshot(state, reason="snapshot", contract=None, timestamp=None):
    """Zapisuje snapshot bieżącego t, unikając duplikatów tego samego stanu."""
    ensure_qbrain_state(state, contract=contract, timestamp=timestamp)
    snapshot = snapshot_world(state, reason, timestamp)
    timeline = state["qbrain"]["timeline"]
    signature = _snapshot_signature(snapshot)
    for existing in reversed(timeline):
        if existing.get("kind") == "snapshot" and _snapshot_signature(existing) == signature:
            return existing
    timeline.append(snapshot)
    state["qbrain"]["timeline"] = _sort_timeline(timeline)[-TIMELINE_MAX_ENTRIES:]
    return snapshot


def record_deed_event(state, deed_record, timestamp=None):
    """Dopisuje czyn gracza jako zdarzenie na osi czasu (bez pełnego snapshotu)."""
    ensure_qbrain_state(state, timestamp=timestamp)
    entry = {
        "kind": "deed_event",
        "complete": False,
        "t": {
            "generation": int(state.get("generation", 0)),
            "timestamp": deed_record.get("timestamp") or timestamp or _now_iso(),
            "date": _timestamp_date(deed_record.get("timestamp") or timestamp),
        },
        "player": deed_record.get("player"),
        "deed": deed_record.get("deed"),
        "region": deed_record.get("region"),
        "morality_after": deed_record.get("morality_after"),
        "fate_path": deed_record.get("fate_path"),
    }
    state["qbrain"]["timeline"].append(entry)
    state["qbrain"]["timeline"] = _sort_timeline(state["qbrain"]["timeline"])[-TIMELINE_MAX_ENTRIES:]
    return entry


def timeline_view(state, limit=80, contract=None):
    """Widok osi czasu dla API i HUD admina."""
    ensure_qbrain_state(state, contract=contract)
    try:
        limit = int(limit)
    except (TypeError, ValueError):
        limit = 80
    limit = _clamp(limit, 1, TIMELINE_MAX_ENTRIES)
    timeline = _sort_timeline(state["qbrain"].get("timeline", []))
    snapshots = [e for e in timeline if e.get("kind") == "snapshot" and e.get("complete")]
    return {
        "ok": True,
        "model": MODEL_NAME,
        "version": MODEL_VERSION,
        "definition": MODEL_DEFINITION,
        "coordinate_model": copy.deepcopy(state["qbrain"]["coordinate_model"]),
        "current_t": {
            "generation": int(state.get("generation", 0)),
            "timestamp": state.get("updated_at"),
            "date": _timestamp_date(state.get("updated_at")),
        },
        "timeline_count": len(timeline),
        "complete_snapshot_count": len(snapshots),
        "timeline": copy.deepcopy(timeline[-limit:]),
        "interpretation": (
            "Oś czasu porządkuje stany przestrzeni 3D według zmiennej obliczeniowej t. "
            "Nie jest dowodem na dodatkowy fizyczny wymiar przestrzenny."
        ),
    }


def _shift_seismic_activity(regions, rng, contract):
    always_safe = set(contract["always_seismic_safe"])
    for region in regions:
        if region.get("region") in always_safe:
            region["seismic_activity"] = 0
            continue
        activity = int(region.get("seismic_activity", 0))
        if activity > 0:
            region["seismic_activity"] = _clamp(activity + rng.randint(-1, 1), 0, 10)
        elif rng.random() < 0.05:
            region["seismic_activity"] = rng.randint(1, 3)
    while len(_seismic_regions(regions)) > _seismic_max(len(regions)):
        weakest = min(_seismic_regions(regions), key=lambda r: int(r["seismic_activity"]))
        weakest["seismic_activity"] = 0
    if len(_seismic_regions(regions)) < 1:
        candidates = [r for r in regions if r.get("region") not in always_safe]
        if candidates:
            most_dangerous = max(candidates, key=lambda r: int(r.get("danger", 0)))
            most_dangerous["seismic_activity"] = 2


def _project_event(step_date, regions, contract):
    rng = random.Random(step_date.year * 372 + step_date.month * 31 + step_date.day)
    seismic = _seismic_regions(regions)
    if seismic:
        max_activity = max(int(r["seismic_activity"]) for r in seismic)
        if rng.random() < 0.06 + max_activity * 0.02:
            quake_region = seismic[rng.randint(0, len(seismic) - 1)]
            magnitude = _round(_clamp(
                2.0 + int(quake_region["seismic_activity"]) * 0.6 + rng.uniform(0.0, 1.5),
                1.0, 9.0), 1)
            display = _region_display(quake_region["region"], contract)
            return {
                "title": "Wstrząs sejsmiczny",
                "description": (
                    f"Ziemia drży pod ruinami regionu {display}. Magnituda {magnitude:.1f}. "
                    "Stworzenia uciekają, a runiczne szczeliny otwierają się w gruncie."
                ),
                "region": quake_region["region"],
                "occurred_at": f"{step_date.isoformat()}T00:00:00",
                "seismic": True,
                "magnitude": magnitude,
            }
    title, description = EVENT_POOL[rng.randint(0, len(EVENT_POOL) - 1)]
    region_names = [r["region"] for r in regions] or ["BielskoBiala"]
    return {
        "title": title,
        "description": description,
        "region": region_names[rng.randint(0, len(region_names) - 1)],
        "occurred_at": f"{step_date.isoformat()}T00:00:00",
        "seismic": False,
        "magnitude": 0.0,
    }


def _apply_projected_earthquake(regions, event):
    if not event.get("seismic"):
        return
    for region in regions:
        if region.get("region") == event.get("region"):
            region["magic_level"] = _clamp(int(region["magic_level"]) + 1, 0, 10)
            region["vegetation"] = _clamp(int(region["vegetation"]) - 1, 0, 10)
            region["danger"] = _clamp(int(region["danger"]) + 1, 0, 10)
            return


def _simulate_step(sim, variant_index, rng, projected_generation, step_date, contract):
    """Jeden krok projekcji; kolejność losowań odpowiada zastosowaniu wariantu w rdzeniu."""
    species = sim["species"]
    regions = sim["regions"]
    scale = contract["variant_mutation_scales"][variant_index]
    leader_name = None
    leader_fitness = -1.0
    for item in species:
        fitness = float(item.get("fitness", 1.0))
        if fitness > leader_fitness:
            leader_fitness = fitness
            leader_name = item.get("name")
    winter = step_date.month in (12, 1, 2)

    species_changes = []
    for item in species:
        before = float(item.get("fitness", 1.0))
        drift = rng.uniform(-scale, scale)
        # Zabezpieczenia Q-BRAIN: decyzja uwzględnia trajektorię, nie tylko losowy dryf.
        if leader_fitness > 1.3 and item.get("name") == leader_name and drift > 0:
            drift *= 0.45
        if before < 0.7:
            drift = max(drift, -0.01) + 0.015
        if winter and "wytrzymałość" in item.get("traits", []):
            drift = max(drift, -0.05)
        item["fitness"] = _round(_clamp(before + drift, 0.3, 2.0), 4)
        new_traits = []
        if item["fitness"] > 1.15 and rng.random() < 0.35:
            trait = TRAIT_POOL[rng.randint(0, len(TRAIT_POOL) - 1)]
            if trait not in item.setdefault("traits", []):
                item["traits"].append(trait)
                new_traits.append(trait)
        species_changes.append({
            "name": item.get("name"),
            "fitness_before": before,
            "fitness_after": item["fitness"],
            "new_traits": new_traits,
        })

    new_species = None
    if projected_generation % 3 == 0 and len(species) < 8:
        name = NEW_SPECIES_POOL[rng.randint(0, len(NEW_SPECIES_POOL) - 1)]
        if all(s.get("name") != name for s in species):
            new_species = {"name": name, "fitness": 1.02, "traits": ["nowa nisza"]}
            species.append(copy.deepcopy(new_species))

    region_change_total = 0
    region_changes = []
    for region in regions:
        changes = {}
        for field in REGION_FIELDS:
            before = int(region.get(field, 0))
            after = _clamp(before + rng.randint(-1, 1), 0, 10)
            region[field] = after
            if after != before:
                region_change_total += abs(after - before)
                changes[field] = {"before": before, "after": after}
        if changes:
            region_changes.append({"region": region.get("region"), "changes": changes})

    _shift_seismic_activity(regions, rng, contract)
    event = _project_event(step_date, regions, contract)
    _apply_projected_earthquake(regions, event)
    metrics = calculate_metrics(species, regions, region_change_total)
    return {
        "generation": projected_generation,
        "date": step_date.isoformat(),
        "metrics": metrics,
        "event": event,
        "species": [
            {"name": s.get("name"), "fitness": s.get("fitness"), "traits": list(s.get("traits", []))}
            for s in species
        ],
        "region_levels": {
            r["region"]: [
                int(r.get("neon_level", 0)), int(r.get("magic_level", 0)),
                int(r.get("danger", 0)), int(r.get("vegetation", 0)),
                int(r.get("seismic_activity", 0)),
            ]
            for r in regions
        },
        "species_changes": species_changes,
        "new_species": new_species,
        "region_changes": region_changes,
    }


def _variant_risks(points, final_species, final_regions, contract):
    risks = []
    min_fitness = min((p["metrics"]["min_fitness"] for p in points), default=1.0)
    max_risk = max((p["metrics"]["risk"] for p in points), default=0.0)
    max_instability = max((p["metrics"]["instability"] for p in points), default=0.0)
    max_home_risk = max((p["metrics"]["seismic_home_risk"] for p in points), default=0.0)
    max_leader_gap = max((p["metrics"]["leader_gap"] for p in points), default=0.0)
    weak = [s for s in final_species if float(s.get("fitness", 1.0)) < 0.7]
    critical = [s for s in final_species if float(s.get("fitness", 1.0)) < 0.45]
    if critical:
        risks.append("ryzyko krytycznego spadku gatunku: " + ", ".join(
            f"{s['name']} ({float(s['fitness']):.2f})" for s in critical))
    elif weak:
        risks.append("słabe gatunki w horyzoncie projekcji: " + ", ".join(
            f"{s['name']} ({float(s['fitness']):.2f})" for s in weak))
    if min_fitness < 0.45:
        risks.append(f"minimalny fitness trajektorii spada do {min_fitness:.2f}")
    if max_leader_gap > 0.45:
        risks.append(f"przewaga lidera rośnie do {max_leader_gap:.2f} ponad średnią")
    if max_home_risk > 0.55:
        risks.append(f"ryzyko sejsmiczne dla domów osiąga {max_home_risk:.2f}")
    if max_instability > 0.55:
        risks.append(f"niestabilność regionów osiąga {max_instability:.2f}")
    high_danger = [r for r in final_regions if int(r.get("danger", 0)) >= 7]
    if high_danger:
        risks.append("regiony o wysokim zagrożeniu na końcu projekcji: " + ", ".join(
            _region_display(r["region"], contract) for r in high_danger))
    if max_risk > 0.65:
        risks.append(f"maksymalne ryzyko trajektorii wynosi {max_risk:.2f}")
    if not risks:
        risks.append("brak krytycznych ryzyk w horyzoncie projekcji; pozostaje niepewność modelu")
    return risks


def _simulate_variant(state, variant_index, generations, contract, base_seed, current_date):
    sim = {
        "species": copy.deepcopy(state.get("species", [])),
        "regions": copy.deepcopy(state.get("regions", [])),
    }
    rng = random.Random(base_seed + variant_index * 100003)
    points = []
    current_generation = int(state.get("generation", 0))
    for step in range(1, generations + 1):
        projected_generation = current_generation + step
        step_date = current_date + timedelta(days=step - 1)
        point = _simulate_step(sim, variant_index, rng, projected_generation, step_date, contract)
        scale = contract["variant_mutation_scales"][variant_index]
        point["t_offset"] = step
        point["uncertainty"] = _round(_clamp(0.08 + math.sqrt(step) * 0.055 + scale * 0.8, 0.0, 0.85))
        points.append(point)

    discounted_utility = 0.0
    for point in points:
        discounted_utility += point["metrics"]["utility"] / (1.0 + 0.08 * point["t_offset"])
    max_risk = max((p["metrics"]["risk"] for p in points), default=0.0)
    terminal_risk = points[-1]["metrics"]["risk"] if points else 0.0
    avg_uncertainty = sum(p["uncertainty"] for p in points) / max(1, len(points))
    min_fitness = min((p["metrics"]["min_fitness"] for p in points), default=1.0)
    decision_score = discounted_utility - 3.0 * max_risk - 1.5 * terminal_risk - 0.5 * avg_uncertainty
    rejected = min_fitness < 0.45 or max_risk > 0.78 or any(
        p["metrics"]["critical_species_count"] > 0 for p in points)
    risks = _variant_risks(points, sim["species"], sim["regions"], contract)
    if rejected:
        risks.insert(0, "wariant odrzucony przez Q-BRAIN: trajektoria przekracza próg bezpieczeństwa")
    return {
        "index": variant_index,
        "name": contract["variant_names"][variant_index],
        "mutation_scale": contract["variant_mutation_scales"][variant_index],
        "decision_score": _round(decision_score),
        "score": _round(decision_score),
        "max_risk": _round(max_risk),
        "terminal_risk": _round(terminal_risk),
        "min_fitness": _round(min_fitness),
        "avg_uncertainty": _round(avg_uncertainty),
        "rejected": rejected,
        "risks": risks,
        "points": points,
        "final_species": copy.deepcopy(sim["species"]),
        "final_regions": copy.deepcopy(sim["regions"]),
    }


def project_variants(state, generations=5, variant_indices=None, contract=None,
                     base_seed=None, current_date=None):
    """Projekcja wariantów ewolucji na N pokoleń; nie mutuje stanu świata."""
    contract = _contract(contract)
    try:
        generations = int(generations)
    except (TypeError, ValueError):
        generations = 5
    generations = int(_clamp(generations, 1, 25))
    current_date = _date_value(current_date)
    current_generation = int(state.get("generation", 0))
    if base_seed is None:
        base_seed = current_date.year * 10000 + current_date.month * 100 + current_date.day + (current_generation + 1) * 7919
    if variant_indices is None:
        variant_indices = [0, 1, 2]
    clean_indices = []
    for value in variant_indices:
        try:
            index = int(value)
        except (TypeError, ValueError):
            continue
        if 0 <= index <= 2 and index not in clean_indices:
            clean_indices.append(index)
    if not clean_indices:
        clean_indices = [0, 1, 2]

    variants = [
        _simulate_variant(state, index, generations, contract, int(base_seed), current_date)
        for index in clean_indices
    ]
    acceptable = [v for v in variants if not v["rejected"]]
    if acceptable:
        recommended = max(acceptable, key=lambda v: v["decision_score"])
        forced = False
    else:
        recommended = min(variants, key=lambda v: (v["max_risk"], -v["decision_score"]))
        forced = True
    runner_up = None
    others = [v for v in variants if v["index"] != recommended["index"]]
    if others:
        runner_up = max(others, key=lambda v: v["decision_score"])
    rejected_names = [v["name"] for v in variants if v["rejected"]]
    reason = (
        f"Q-BRAIN 4D porównał trajektorie {generations} pokoleń. "
        f"Wariant {recommended['name']} ma wynik decyzyjny {recommended['decision_score']:.2f}, "
        f"maksymalne ryzyko {recommended['max_risk']:.2f} i minimalny fitness {recommended['min_fitness']:.2f}."
    )
    if runner_up:
        reason += (
            f" Najbliższy konkurent: {runner_up['name']} "
            f"({runner_up['decision_score']:.2f}, ryzyko {runner_up['max_risk']:.2f})."
        )
    if rejected_names:
        reason += " Odrzucone warianty: " + ", ".join(rejected_names) + "."
    if forced:
        reason += " Wszystkie warianty przekroczyły próg bezpieczeństwa; wybrano najmniejsze ryzyko."

    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "simulation_only": True,
        "world_mutated": False,
        "current_t": {
            "generation": current_generation,
            "date": current_date.isoformat(),
        },
        "horizon_generations": generations,
        "base_seed": int(base_seed),
        "variants": variants,
        "recommended_variant": {
            "index": recommended["index"],
            "name": recommended["name"],
            "decision_score": recommended["decision_score"],
            "max_risk": recommended["max_risk"],
            "min_fitness": recommended["min_fitness"],
            "forced_by_safety": forced,
        },
        "decision_reason": reason,
        "uncertainty_note": (
            "Projekcja jest scenariuszem obliczeniowym w zmiennej czasu t; "
            "niepewność rośnie wraz z horyzontem i nie jest gwarancją przyszłości."
        ),
    }


def projection_summary(projection):
    """Krótki zapis projekcji do stanu i samokrytyki NEON-a."""
    return {
        "model": MODEL_NAME,
        "current_generation": projection.get("current_t", {}).get("generation"),
        "horizon_generations": projection.get("horizon_generations"),
        "recommended_variant": copy.deepcopy(projection.get("recommended_variant")),
        "decision_reason": projection.get("decision_reason"),
        "variants": [
            {
                "index": v.get("index"),
                "name": v.get("name"),
                "decision_score": v.get("decision_score"),
                "max_risk": v.get("max_risk"),
                "terminal_risk": v.get("terminal_risk"),
                "min_fitness": v.get("min_fitness"),
                "avg_uncertainty": v.get("avg_uncertainty"),
                "rejected": v.get("rejected"),
                "risks": list(v.get("risks", [])),
            }
            for v in projection.get("variants", [])
        ],
    }


def record_projection_decision(state, projection, chosen_index, generation, timestamp=None):
    ensure_qbrain_state(state, timestamp=timestamp)
    summary = projection_summary(projection)
    summary["chosen_index"] = chosen_index
    summary["generation"] = generation
    summary["timestamp"] = timestamp or _now_iso()
    state["qbrain"]["last_projection"] = summary
    state["qbrain"]["decision_log"].append(copy.deepcopy(summary))
    state["qbrain"]["decision_log"] = state["qbrain"]["decision_log"][-DECISION_LOG_MAX_ENTRIES:]
    return summary


def record_analysis(state, kind, payload, timestamp=None):
    ensure_qbrain_state(state, timestamp=timestamp)
    if kind == "projection":
        state["qbrain"]["last_projection"] = projection_summary(payload)
    elif kind == "forecast":
        state["qbrain"]["last_forecast"] = copy.deepcopy(payload)
    elif kind == "deed_simulation":
        state["qbrain"]["last_deed_simulation"] = copy.deepcopy(payload)
    state["qbrain"]["analysis_log"].append({
        "kind": kind,
        "timestamp": timestamp or _now_iso(),
        "generation": int(state.get("generation", 0)),
    })
    state["qbrain"]["analysis_log"] = state["qbrain"]["analysis_log"][-ANALYSIS_LOG_MAX_ENTRIES:]


def _linear_slope(points):
    if len(points) < 2:
        return None
    xs = [float(p[0]) for p in points]
    ys = [float(p[1]) for p in points]
    if len(set(xs)) < 2:
        return None
    mean_x = sum(xs) / len(xs)
    mean_y = sum(ys) / len(ys)
    denominator = sum((x - mean_x) ** 2 for x in xs)
    if denominator == 0:
        return None
    return sum((x - mean_x) * (y - mean_y) for x, y in zip(xs, ys)) / denominator


def _historical_region_slopes(state):
    ensure_qbrain_state(state)
    snapshots = [
        e for e in state["qbrain"].get("timeline", [])
        if e.get("kind") == "snapshot" and e.get("complete")
    ]
    slopes = {}
    for region in state.get("regions", []):
        name = region.get("region")
        slopes[name] = {}
        for field in REGION_FIELDS + ("seismic_activity",):
            points = []
            for snapshot in snapshots:
                generation = snapshot.get("t", {}).get("generation")
                for item in snapshot.get("space", {}).get("regions", []):
                    if item.get("region") == name:
                        points.append((generation, item.get(field, 0)))
            slopes[name][field] = _linear_slope(points)
    return slopes


def _seismic_probability(activity, danger):
    if activity <= 0:
        return 0.0
    return _clamp(0.06 + activity * 0.025 + danger * 0.005, 0.0, 0.65)


def _risk_level(probability, activity):
    if activity <= 0:
        return "bezpieczny"
    if probability >= 0.75:
        return "wysokie"
    if probability >= 0.45:
        return "podwyższone"
    if probability >= 0.2:
        return "umiarkowane"
    return "niskie"


def _species_region_affinity(species, region):
    traits = set(species.get("traits", []))
    score = 0.0
    neon = int(region.get("neon_level", 0))
    magic = int(region.get("magic_level", 0))
    danger = int(region.get("danger", 0))
    vegetation = int(region.get("vegetation", 0))
    name = region.get("region")
    if "wrażliwość na magię" in traits or "magia" in traits:
        score += magic * 0.55
    if "świetlista aura" in traits:
        score += magic * 0.3 + neon * 0.25
    if "kamuflaż neonowy" in traits or "świecące oczy" in traits:
        score += neon * 0.45
    if "cichy krok" in traits:
        score += vegetation * 0.4
    if "wytrzymałość" in traits:
        score += danger * 0.3 + vegetation * 0.1
    if "odporność na mróz" in traits:
        score += 1.2 if name in {"Bialystok", "Olsztyn", "BielskoBiala", "Rzeszow", "Gdansk"} else 0.1
    if "lot" in traits or "inteligencja" in traits:
        score += magic * 0.3 + neon * 0.2
    if "szybkość" in traits or "nocny łowca" in traits:
        score += danger * 0.2 + (10 - vegetation) * 0.12
    if "powolność" in traits:
        score += vegetation * 0.35 - danger * 0.1
    if "ulotność" in traits:
        score += magic * 0.25 + vegetation * 0.2
    score += float(species.get("fitness", 1.0)) * 0.15
    return score


def _migration_forecast(state, projection, contract):
    """Prognoza migracji z regułami archipelagu (wyspy, morze, mosty, portale).

    Gatunki lądowe przemieszczają się między wyspami tylko trasą morską,
    mostem albo portalem NEON-a; kruki runiczne latają nad morzem.
    Projekcja Q-BRAIN uwzględnia czas podróży i rzadkość portali.
    """
    recommended_index = projection["recommended_variant"]["index"]
    variant = next(v for v in projection["variants"] if v["index"] == recommended_index)
    current_regions = state.get("regions", [])
    final_regions = variant["final_regions"]
    final_species = {s["name"]: s for s in variant["final_species"]}
    migrations = []
    for species in state.get("species", []):
        current_best = max(current_regions, key=lambda r: _species_region_affinity(species, r), default=None)
        projected_species = final_species.get(species["name"], species)
        if not current_best:
            continue
        can_fly = bool(_archipelago and _archipelago.species_can_fly(species))
        ranked = sorted(final_regions, key=lambda r: _species_region_affinity(projected_species, r), reverse=True)
        projected_best = None
        route = None
        for candidate in ranked:
            if _archipelago is None:
                projected_best = candidate
                route = {"feasible": True, "mode": "land", "legs": [], "total_minutes": 0, "islands": []}
                break
            candidate_route = _archipelago.find_route(
                current_best["region"], candidate["region"], allow_portal=False, can_fly=can_fly)
            if candidate_route["feasible"]:
                projected_best = candidate
                route = candidate_route
                break
        if projected_best is None:
            # Tylko portal NEON-a łączy te wyspy: migracja możliwa, ale rzadka.
            for candidate in ranked:
                candidate_route = _archipelago.find_route(
                    current_best["region"], candidate["region"], allow_portal=True, can_fly=can_fly)
                if candidate_route["feasible"]:
                    projected_best = candidate
                    route = candidate_route
                    break
        if projected_best is None:
            continue
        current_score = _species_region_affinity(species, current_best)
        projected_score = _species_region_affinity(projected_species, projected_best)
        fitness_delta = float(projected_species.get("fitness", 1.0)) - float(species.get("fitness", 1.0))
        movement_pressure = _clamp(abs(projected_score - current_score) / 6.0 + abs(fitness_delta), 0.0, 0.85)
        if projected_best["region"] != current_best["region"]:
            movement_pressure = _clamp(movement_pressure + 0.18, 0.0, 0.85)
        if route["mode"] == "portal":
            movement_pressure = _clamp(movement_pressure * 0.5, 0.0, 0.85)
        elif route["mode"] in ("sea", "mixed"):
            movement_pressure = _clamp(movement_pressure * 0.8, 0.0, 0.85)
        migrations.append({
            "species": species["name"],
            "model_inferred_current_region": current_best["region"],
            "model_inferred_current_region_pl": _region_display(current_best["region"], contract),
            "projected_region": projected_best["region"],
            "projected_region_pl": _region_display(projected_best["region"], contract),
            "from_island": _archipelago.island_of(current_best["region"]) if _archipelago else None,
            "to_island": _archipelago.island_of(projected_best["region"]) if _archipelago else None,
            "from_island_pl": _archipelago.island_display(current_best["region"]) if _archipelago else None,
            "to_island_pl": _archipelago.island_display(projected_best["region"]) if _archipelago else None,
            "migration_mode": route["mode"],
            "route": route["legs"],
            "travel_minutes": route["total_minutes"],
            "can_fly": can_fly,
            "movement_likelihood": _round(movement_pressure),
            "fitness_before": species.get("fitness"),
            "fitness_projected": projected_species.get("fitness"),
            "basis": "cechy gatunku, fitness, poziomy regionów oraz reguły archipelagu (morze/most/portal; lot dla kruków)",
            "observation_status": "wniosek modelu, nie bezpośrednia obserwacja pozycji stworzeń",
        })
    return migrations


def _weather_probabilities(month, avg_neon, avg_magic, avg_vegetation, event_title):
    if event_title == "Burza neonowa":
        return {"Clear": 0.0, "Rain": 0.0, "Snow": 0.0, "NeonStorm": 1.0}
    # Wizja artystyczna: cyfrowy świat deszczu i wody — deszcz dominuje.
    if month in (12, 1, 2):
        probs = {"Clear": 0.18, "Rain": 0.42, "Snow": 0.32, "NeonStorm": 0.08}
    elif month in (6, 7, 8):
        probs = {"Clear": 0.25, "Rain": 0.50, "Snow": 0.0, "NeonStorm": 0.25}
    else:
        probs = {"Clear": 0.22, "Rain": 0.52, "Snow": 0.04, "NeonStorm": 0.22}
    probs["NeonStorm"] += max(0.0, (avg_magic - 2.0) * 0.02 + (avg_neon - 2.0) * 0.01)
    probs["Rain"] += max(0.0, (avg_vegetation - 2.0) * 0.008)
    if month in (12, 1, 2):
        probs["Snow"] += max(0.0, (2.0 - avg_neon) * 0.01)
    total = sum(max(0.0, v) for v in probs.values()) or 1.0
    return {k: _round(max(0.0, v) / total) for k, v in probs.items()}


def _temperature_estimate(region, month, weather_probs):
    temperature = MONTH_BASE_TEMPERATURE[_clamp(month - 1, 0, 11)]
    temperature += REGION_TEMPERATURE_CORRECTION.get(region.get("region"), 0.0)
    temperature += int(region.get("neon_level", 0)) * 0.3
    temperature -= int(region.get("vegetation", 0)) * 0.2
    temperature += weather_probs.get("Snow", 0.0) * -2.0
    temperature += weather_probs.get("Rain", 0.0) * -1.0
    temperature += weather_probs.get("NeonStorm", 0.0) * 1.0
    return _round(temperature, 2)


def forecast(state, horizon_generations=5, horizon_days=7, contract=None, current_date=None):
    """Prognoza Q-BRAIN: regiony, sejsmika, migracje i pogoda w horyzoncie czasu."""
    contract = _contract(contract)
    current_date = _date_value(current_date)
    try:
        horizon_days = int(horizon_days)
    except (TypeError, ValueError):
        horizon_days = 7
    horizon_days = int(_clamp(horizon_days, 1, 31))
    projection = project_variants(
        state, generations=horizon_generations, contract=contract, current_date=current_date)
    recommended_index = projection["recommended_variant"]["index"]
    variant = next(v for v in projection["variants"] if v["index"] == recommended_index)
    final_by_region = {r["region"]: r for r in variant["final_regions"]}
    slopes = _historical_region_slopes(state)
    horizon = projection["horizon_generations"]

    region_forecasts = []
    for region in state.get("regions", []):
        name = region["region"]
        projected = final_by_region.get(name, region)
        projected_levels = {}
        trends = {}
        for field in REGION_FIELDS + ("seismic_activity",):
            current_value = int(region.get(field, 0))
            projected_value = int(projected.get(field, current_value))
            projected_levels[field] = projected_value
            historical_slope = slopes.get(name, {}).get(field)
            projected_slope = (projected_value - current_value) / max(1, horizon)
            trends[field] = {
                "per_generation": _round(historical_slope if historical_slope is not None else projected_slope),
                "source": "historia snapshotów" if historical_slope is not None else "projekcja Q-BRAIN",
                "delta_horizon": projected_value - current_value,
            }

        survival_probability = 1.0
        strong_survival_probability = 1.0
        expected_magnitudes = []
        for point in variant["points"]:
            levels = point["region_levels"].get(name, [0, 0, 0, 0, 0])
            activity = int(levels[4])
            danger = int(levels[2])
            p = _seismic_probability(activity, danger)
            survival_probability *= (1.0 - p)
            strong_p = p * 0.25 if activity >= 5 else 0.0
            strong_survival_probability *= (1.0 - strong_p)
            if activity > 0:
                expected_magnitudes.append(2.0 + activity * 0.6 + 0.75)
        any_quake_probability = 1.0 - survival_probability
        strong_quake_probability = 1.0 - strong_survival_probability
        activity = int(region.get("seismic_activity", 0))
        region_forecasts.append({
            "region": name,
            "region_pl": _region_display(name, contract),
            "current": {field: int(region.get(field, 0)) for field in REGION_FIELDS + ("seismic_activity",)},
            "projected": projected_levels,
            "trends": trends,
            "seismic": {
                "is_seismic_region": activity > 0,
                "always_safe": name in set(contract["always_seismic_safe"]),
                "probability_any_quake": _round(any_quake_probability),
                "probability_strong_quake": _round(strong_quake_probability),
                "expected_magnitude": _round(sum(expected_magnitudes) / len(expected_magnitudes), 2) if expected_magnitudes else 0.0,
                "risk_level": _risk_level(any_quake_probability, activity),
                "rule": "prognoza nie tworzy sejsmiki w regionach bezpiecznych",
            },
        })

    current_metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
    final_metrics = variant["points"][-1]["metrics"] if variant["points"] else current_metrics
    weather_probs = _weather_probabilities(
        current_date.month,
        final_metrics["avg_neon_level"],
        final_metrics["avg_magic_level"],
        final_metrics["avg_vegetation"],
        (state.get("event") or {}).get("title"),
    )
    dominant_weather = max(weather_probs, key=weather_probs.get)
    weather_days = []
    for offset in range(horizon_days):
        day = current_date + timedelta(days=offset)
        probs = _weather_probabilities(
            day.month,
            final_metrics["avg_neon_level"],
            final_metrics["avg_magic_level"],
            final_metrics["avg_vegetation"],
            (state.get("event") or {}).get("title") if offset == 0 else None,
        )
        weather_days.append({
            "date": day.isoformat(),
            "probabilities": probs,
            "dominant_weather": max(probs, key=probs.get),
        })
    temperature_trends = []
    for region in state.get("regions", []):
        projected = final_by_region.get(region["region"], region)
        current_temp = _temperature_estimate(region, current_date.month, weather_probs)
        projected_temp = _temperature_estimate(projected, current_date.month, weather_probs)
        temperature_trends.append({
            "region": region["region"],
            "region_pl": _region_display(region["region"], contract),
            "temperature_current_c": current_temp,
            "temperature_projected_c": projected_temp,
            "delta_c": _round(projected_temp - current_temp, 2),
        })

    migrations = _migration_forecast(state, projection, contract)
    seismic_sorted = sorted(
        region_forecasts,
        key=lambda r: r["seismic"]["probability_any_quake"],
        reverse=True,
    )
    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "simulation_only": True,
        "world_mutated": False,
        "current_t": projection["current_t"],
        "horizon_generations": horizon,
        "horizon_days": horizon_days,
        "recommended_variant": projection["recommended_variant"],
        "projection_summary": projection_summary(projection),
        "regions": region_forecasts,
        "highest_seismic_risk": [
            {
                "region": r["region"],
                "region_pl": r["region_pl"],
                "probability_any_quake": r["seismic"]["probability_any_quake"],
                "probability_strong_quake": r["seismic"]["probability_strong_quake"],
                "risk_level": r["seismic"]["risk_level"],
            }
            for r in seismic_sorted[:5]
        ],
        "species_migrations": migrations,
        "weather": {
            "probabilities": weather_probs,
            "dominant_weather": dominant_weather,
            "days": weather_days,
            "temperature_trends": temperature_trends,
            "basis": "pora roku z czasu rzeczywistego, poziomy regionów z projekcji oraz wydarzenie NEON-a",
        },
        "uncertainty": {
            "avg_projection_uncertainty": variant["avg_uncertainty"],
            "note": "Prognoza jest scenariuszem w zmiennej czasu t; decyzje graczy i rzadkie wydarzenia mogą zmienić trajektorię.",
        },
    }


def _fate_path(morality, contract):
    if morality >= contract["fate_pure_threshold"]:
        return "Pure"
    if morality <= contract["fate_guilty_threshold"]:
        return "Guilty"
    return "Neutral"


def _market_multiplier(morality):
    return _round(_clamp(1.0 - morality * 0.0025, 0.8, 1.35))


def _aggression_multiplier(morality):
    return _round(_clamp(1.0 - morality * 0.004, 0.6, 1.5))


def _fate_quest(path):
    quests = {
        "Pure": {"quest_id": "Fate_Pure_Guardian", "title": "Strażnik czystych"},
        "Guilty": {"quest_id": "Fate_Guilty_Redemption", "title": "Droga odkupienia"},
        "Neutral": {"quest_id": "Fate_Neutral_Path", "title": "Ścieżka losu"},
    }
    return dict(quests[path])


def _apply_deed_region_effect(state, deed, region):
    if not region:
        return None
    for item in state.get("regions", []):
        if item.get("region") != region:
            continue
        before = copy.deepcopy(item)
        if deed in {"DestroyedProperty", "HarmedSurvivor", "StoleResource", "LootedRuins"}:
            item["danger"] = _clamp(int(item["danger"]) + 1, 0, 10)
        if deed == "DestroyedProperty":
            item["vegetation"] = _clamp(int(item["vegetation"]) - 1, 0, 10)
            item["neon_level"] = _clamp(int(item["neon_level"]) - 1, 0, 10)
        if deed in {"HelpedSurvivor", "SavedLife", "RescuedFromRubble", "CompletedQuest"}:
            item["danger"] = _clamp(int(item["danger"]) - 1, 0, 10)
        if deed == "OfferedToNeon":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
        if deed == "DefiledNeonCore":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
            item["neon_level"] = _clamp(int(item["neon_level"]) + 1, 0, 10)
            item["danger"] = _clamp(int(item["danger"]) + 2, 0, 10)
        if deed == "LootedRuins":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
        return {"region": region, "before": before, "after": copy.deepcopy(item)}
    return None


def simulate_deed(state, player, deed, region=None, generations=5,
                  current_morality=None, contract=None, current_date=None):
    """Symuluje konsekwencje czynu w czasie; nie rejestruje czynu i nie mutuje świata."""
    contract = _contract(contract)
    current_date = _date_value(current_date)
    if deed not in contract["deed_weights"]:
        raise ValueError(f"Nieznany czyn: {deed}")
    player_record = (state.get("players") or {}).get(player, {})
    morality_before = float(current_morality if current_morality is not None else player_record.get("morality", 0.0))
    weight = float(contract["deed_weights"][deed])
    morality_after = _round(_clamp(
        morality_before + weight,
        contract["morality_min"],
        contract["morality_max"],
    ))
    path_before = _fate_path(morality_before, contract)
    path_after = _fate_path(morality_after, contract)

    baseline = project_variants(state, generations=generations, contract=contract, current_date=current_date)
    deed_state = copy.deepcopy(state)
    region_effect = _apply_deed_region_effect(deed_state, deed, region)
    deed_projection = project_variants(deed_state, generations=generations, contract=contract, current_date=current_date)

    def recommended_variant(projection):
        index = projection["recommended_variant"]["index"]
        return next(v for v in projection["variants"] if v["index"] == index)

    baseline_variant = recommended_variant(baseline)
    deed_variant = recommended_variant(deed_projection)
    baseline_final = baseline_variant["points"][-1]["metrics"] if baseline_variant["points"] else {}
    deed_final = deed_variant["points"][-1]["metrics"] if deed_variant["points"] else {}
    risk_delta = _round(deed_variant["max_risk"] - baseline_variant["max_risk"])
    score_delta = _round(deed_variant["decision_score"] - baseline_variant["decision_score"])

    if deed == "DefiledNeonCore" or path_after == "Guilty" and path_before != "Guilty":
        recommendation = "intervene_with_redemption"
        recommendation_pl = "NEON powinien zareagować zadaniem odkupienia i ostrzeżeniem."
    elif weight < 0 and (risk_delta > 0.08 or morality_after <= contract["fate_guilty_threshold"]):
        recommendation = "warn_player"
        recommendation_pl = "NEON powinien ostrzec gracza: projekcja pokazuje wzrost ryzyka losu."
    elif weight > 0:
        recommendation = "reinforce"
        recommendation_pl = "NEON powinien wzmocnić czyn komunikatem i zadaniem zgodnym ze ścieżką losu."
    else:
        recommendation = "observe"
        recommendation_pl = "NEON powinien obserwować dalsze wybory gracza."

    # Projekcja moralności przy podążaniu za zadaniem losu; bez kolejnych czynów
    # moralność po czynie pozostaje bazą, a zadanie tworzy presję powrotu/ochrony.
    horizon = deed_projection["horizon_generations"]
    if path_after == "Pure":
        projected_morality = _clamp(morality_after + horizon * 1.5, contract["morality_min"], contract["morality_max"])
    elif path_after == "Guilty":
        projected_morality = _clamp(morality_after + horizon * 2.0, contract["morality_min"], contract["morality_max"])
    else:
        projected_morality = morality_after

    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "simulation_only": True,
        "world_mutated": False,
        "deed_registered": False,
        "player": player,
        "deed": deed,
        "region": region,
        "region_pl": _region_display(region, contract) if region else None,
        "deed_weight": weight,
        "morality_before": _round(morality_before),
        "morality_after": morality_after,
        "fate_path_before": path_before,
        "fate_path_after": path_after,
        "path_changed": path_before != path_after,
        "market_price_multiplier_before": _market_multiplier(morality_before),
        "market_price_multiplier_after": _market_multiplier(morality_after),
        "creature_aggression_multiplier_before": _aggression_multiplier(morality_before),
        "creature_aggression_multiplier_after": _aggression_multiplier(morality_after),
        "fate_quest": _fate_quest(path_after),
        "projected_morality_if_fate_quest_followed": _round(projected_morality),
        "region_effect": region_effect,
        "baseline_projection": projection_summary(baseline),
        "deed_projection": projection_summary(deed_projection),
        "delta": {
            "decision_score": score_delta,
            "max_risk": risk_delta,
            "terminal_risk": _round(deed_variant["terminal_risk"] - baseline_variant["terminal_risk"]),
            "avg_danger": _round(deed_final.get("avg_danger", 0) - baseline_final.get("avg_danger", 0)),
            "seismic_home_risk": _round(deed_final.get("seismic_home_risk", 0) - baseline_final.get("seismic_home_risk", 0)),
            "min_fitness": _round(deed_final.get("min_fitness", 0) - baseline_final.get("min_fitness", 0)),
        },
        "neon_recommendation": recommendation,
        "neon_recommendation_pl": recommendation_pl,
        "uncertainty_note": (
            "Symulacja pokazuje scenariusz konsekwencji w zmiennej czasu t. "
            "Nie rejestruje czynu; rzeczywista decyzja NEON-a następuje po POST /deed."
        ),
    }


def admin_text(state, contract=None):
    """Krótki raport Q-BRAIN dla czatu admina."""
    contract = _contract(contract)
    fc = forecast(state, horizon_generations=5, horizon_days=7, contract=contract)
    rec = fc["recommended_variant"]
    top = fc["highest_seismic_risk"][0] if fc["highest_seismic_risk"] else None
    migrations = sorted(fc["species_migrations"], key=lambda m: m["movement_likelihood"], reverse=True)
    migration_text = "brak wyraźnych migracji"
    if migrations:
        m = migrations[0]
        migration_text = (
            f"{m['species']}: {m['model_inferred_current_region_pl']} -> {m['projected_region_pl']} "
            f"(prawdopodobieństwo ruchu {m['movement_likelihood']:.2f})"
        )
    seismic_text = "brak regionów sejsmicznych"
    if top:
        seismic_text = (
            f"{top['region_pl']} {top['probability_any_quake']:.2f} "
            f"(silny wstrząs {top['probability_strong_quake']:.2f})"
        )
    return (
        f"Q-BRAIN 4D — świat jako przestrzeń 3D + zmienna czasu t. "
        f"Pokolenie {fc['current_t']['generation']}; rekomendowany wariant: {rec['name']} "
        f"(wynik {rec['decision_score']:.2f}, ryzyko {rec['max_risk']:.2f}). "
        f"Najwyższe ryzyko sejsmiczne: {seismic_text}. "
        f"Migracja: {migration_text}. Pogoda dominująca: {fc['weather']['dominant_weather']}. "
        f"To projekcja obliczeniowa, nie dowód dodatkowego wymiaru przestrzennego."
    )
