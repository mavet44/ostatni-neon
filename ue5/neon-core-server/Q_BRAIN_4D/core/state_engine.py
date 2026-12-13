#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Silnik stanu Q-BRAIN 4D: stan świata S(x, y, z, t) i jego metryki.

Silnik stanu utrzymuje gałąź ``state["qbrain"]``: oś czasu snapshotów,
pamięć (krótko-/długoterminowa, przestrzenna, epizodyczna i kontrfaktyczna),
dziennik epistemiczny oraz dzienniki decyzji i analiz. Snapshot jest pełnym
zapisem przestrzeni 3D w jednym indeksie stanu ``t``; metryki są mierzalnymi
wynikami, na których benchmarki oceniają trafność predykcji (zasada
fundamentalna: inteligencja oceniana mierzalnymi wynikami).
"""

from __future__ import annotations

import copy
import hashlib
import json

from .coordinate_system import (
    ANALYSIS_LOG_MAX_ENTRIES,
    DECISION_LOG_MAX_ENTRIES,
    EPISTEMIC_JOURNAL_MAX_ENTRIES,
    ENTROPY_STATUS,
    FUNDAMENTAL_PRINCIPLE,
    IMPLEMENTED_VARIANT,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    MODEL_VERSION,
    PACKAGE_VERSION,
    QUANTUM_STATUS,
    PLANCK_STATUS,
    REGION_ISLAND_FALLBACK,
    SCIENTIFIC_STATUS,
    TIMELINE_MAX_ENTRIES,
    VARIANT_PLAN,
    game_scale,
    virtual_planck_scale,
    clamp_value as _clamp,
    coordinate_model,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
    seismic_regions as _seismic_regions,
    timestamp_date as _timestamp_date,
)


def _archipelago_snapshot():
    try:
        import archipelago as _archipelago

        return {
            "islands": {i["id"]: list(i["regions"]) for i in _archipelago.ISLANDS},
            "region_island": dict(_archipelago.REGION_ISLAND),
            "migration_rule": "lądowe: morze/most/portal; latające: lot nad morzem",
        }
    except Exception:
        islands = {}
        for region, island in REGION_ISLAND_FALLBACK.items():
            islands.setdefault(island, []).append(region)
        return {
            "islands": islands,
            "region_island": dict(REGION_ISLAND_FALLBACK),
            "migration_rule": "lądowe: morze/most/portal; latające: lot nad morzem",
        }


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
        "epistemic_status": "observed_fact",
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
            "archipelago": _archipelago_snapshot(),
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
            "epistemic_status": "observed_fact",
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


def _memory_defaults():
    return {
        "short_term": [],
        "long_term": {},
        "spatial": {},
        "episodic": [],
        "counterfactual": [],
        "epistemic_policy": (
            "Fakty zaobserwowane (observed_fact) są przechowywane oddzielnie od "
            "przewidywań (prediction), hipotez (hypothesis), symulacji "
            "(simulation) i scenariuszy kontrfaktycznych (counterfactual)."
        ),
    }


def _variant_defaults():
    return {
        "implemented": IMPLEMENTED_VARIANT,
        "implemented_role": "Q-BRAIN C jest punktem startowym projektu i bieżącą implementacją v1.0",
        "variant_plan": copy.deepcopy(VARIANT_PLAN),
        "quantum_status": QUANTUM_STATUS,
    }


def _backend_defaults():
    return {
        "active_variant": IMPLEMENTED_VARIANT,
        "classical_backend": "ClassicalBackend",
        "quantum_backend": "QuantumBackendStub",
        "hybrid_backend": "HybridBackend",
        "quantum_hardware_available": False,
        "delegation_policy": "H deleguje do Q tylko po benchmarkowym wykazaniu rzeczywistej przewagi; bez sprzętu przewaga = brak",
        "last_backend_benchmark": None,
        "last_delegation_decision": None,
    }


def _entropy_defaults():
    return {
        "model": "Entropia NEON-a",
        "version": 1,
        "status": ENTROPY_STATUS,
        "target_entropy": 0.5,
        "target_band": [0.35, 0.65],
        "artificial_budget": 0.5,
        "artificial_injection": 0.0,
        "budget_spent_total": 0.0,
        "last_measurement": None,
        "last_decision": None,
        "history": [],
    }


def _planck_defaults():
    return {
        "virtual_planck_scale": virtual_planck_scale(),
        "planck_status": PLANCK_STATUS,
        "default_lod": "microcell",
        "neuron_grid_lod": "chunk",
        "last_grid_summary": None,
    }


def _self_critical_defaults():
    return {
        "principle": "Q-BRAIN nie ufa samemu sobie",
        "engine": "SelfCriticalEngine",
        "action_gate": None,
        "last_meta_assessment": None,
        "confidence_calibration": {
            "samples": 0,
            "mae": 0.0,
            "bias": 0.0,
            "confidence_multiplier": 1.0,
            "last_error_class": None,
            "last_decision_id": None,
        },
    }


def _qpy_control_defaults():
    return {
        "language": "QPY SPATIAL jako język sterowania Q-BRAIN",
        "program_id": "qbrain_control",
        "object_types": ["Sphere", "Node", "Link", "Ring", "Vector", "Gate", "Field", "TimeNode"],
        "last_control": None,
        "last_edit_decision_id": None,
    }


def _dual_clock_defaults():
    return {
        "macro_time": "czas gry/rzeczywisty, krok 1/30 s, dzień/noc z zegara gracza",
        "atto_time": "mikro-czas obliczeniowy; parametr symulacji, nie rzeczywiste obliczenia attosekundowe",
        "execution_mode": "atto",
        "last_atto_stats": None,
        "last_universe_run": None,
    }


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
        "release": MODEL_RELEASE,
        "package": "Q_BRAIN_4D",
        "package_version": PACKAGE_VERSION,
        "definition": MODEL_DEFINITION,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "coordinate_model": coordinate_model(),
        "variant": _variant_defaults(),
        "backend": _backend_defaults(),
        "entropy": _entropy_defaults(),
        "planck": _planck_defaults(),
        "game_scale": game_scale(),
        "dual_clock": _dual_clock_defaults(),
        "atto": _dual_clock_defaults(),
        "qpy_control": _qpy_control_defaults(),
        "self_critical": _self_critical_defaults(),
        "timeline": [],
        "last_projection": None,
        "last_forecast": None,
        "last_deed_simulation": None,
        "decision_log": [],
        "analysis_log": [],
        "epistemic_journal": [],
        "memory": _memory_defaults(),
        "neural_network": None,
        "sphere": None,
        "rings": None,
        "last_cognitive_cycle": None,
        "last_benchmark": None,
    }
    for key, value in defaults.items():
        if key not in qbrain:
            qbrain[key] = copy.deepcopy(value)
            changed = True

    if qbrain.get("definition") != MODEL_DEFINITION:
        qbrain["definition"] = MODEL_DEFINITION
        changed = True
    # Model współrzędnych v1.0 dopisuje formalną definicję t i zasadę
    # fundamentalną; klucze zgodności API pozostają bez zmian.
    if qbrain.get("coordinate_model") != coordinate_model():
        qbrain["coordinate_model"] = coordinate_model()
        changed = True
    if qbrain.get("variant") != _variant_defaults():
        qbrain["variant"] = _variant_defaults()
        changed = True
    backend = qbrain.get("backend")
    if not isinstance(backend, dict):
        qbrain["backend"] = _backend_defaults()
        changed = True
    else:
        for key, value in _backend_defaults().items():
            if key not in backend:
                backend[key] = copy.deepcopy(value)
                changed = True
    entropy = qbrain.get("entropy")
    if not isinstance(entropy, dict):
        qbrain["entropy"] = _entropy_defaults()
        changed = True
    else:
        for key, value in _entropy_defaults().items():
            if key not in entropy:
                entropy[key] = copy.deepcopy(value)
                changed = True
    planck = qbrain.get("planck")
    if not isinstance(planck, dict):
        qbrain["planck"] = _planck_defaults()
        changed = True
    else:
        for key, value in _planck_defaults().items():
            if key not in planck:
                planck[key] = copy.deepcopy(value)
                changed = True
        if planck.get("virtual_planck_scale") != virtual_planck_scale():
            planck["virtual_planck_scale"] = virtual_planck_scale()
            changed = True
    if qbrain.get("game_scale") != game_scale():
        qbrain["game_scale"] = game_scale()
        changed = True
    for branch, branch_defaults in (
        ("dual_clock", _dual_clock_defaults()),
        ("atto", _dual_clock_defaults()),
        ("qpy_control", _qpy_control_defaults()),
        ("self_critical", _self_critical_defaults()),
    ):
        current = qbrain.get(branch)
        if not isinstance(current, dict):
            qbrain[branch] = copy.deepcopy(branch_defaults)
            changed = True
        else:
            for key, value in branch_defaults.items():
                if key not in current:
                    current[key] = copy.deepcopy(value)
                    changed = True
            if branch == "self_critical":
                calibration = current.get("confidence_calibration")
                if not isinstance(calibration, dict):
                    current["confidence_calibration"] = copy.deepcopy(branch_defaults["confidence_calibration"])
                    changed = True
                else:
                    for key, value in branch_defaults["confidence_calibration"].items():
                        if key not in calibration:
                            calibration[key] = copy.deepcopy(value)
                            changed = True
    memory = qbrain.get("memory")
    if not isinstance(memory, dict):
        qbrain["memory"] = _memory_defaults()
        changed = True
    else:
        for key, value in _memory_defaults().items():
            if key not in memory:
                memory[key] = copy.deepcopy(value)
                changed = True

    if not qbrain.get("timeline"):
        qbrain["timeline"] = _historical_timeline_entries(state)
        qbrain["timeline"].append(snapshot_world(state, "qbrain_initialized", timestamp))
        changed = True
    else:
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
    qbrain["epistemic_journal"] = qbrain.get("epistemic_journal", [])[-EPISTEMIC_JOURNAL_MAX_ENTRIES:]
    return changed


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
        "epistemic_status": "observed_fact",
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


def state_fingerprint(state):
    """Hash mierzalnego stanu świata (gatunki, regiony, pokolenie, wydarzenie)."""
    payload = {
        "generation": int(state.get("generation", 0)),
        "species": [
            {"name": s.get("name"), "fitness": s.get("fitness"), "traits": list(s.get("traits", []))}
            for s in state.get("species", [])
        ],
        "regions": [
            {
                "region": r.get("region"),
                "neon_level": r.get("neon_level"),
                "magic_level": r.get("magic_level"),
                "danger": r.get("danger"),
                "vegetation": r.get("vegetation"),
                "seismic_activity": r.get("seismic_activity"),
            }
            for r in state.get("regions", [])
        ],
        "event": (state.get("event") or {}).get("title"),
    }
    canonical = json.dumps(payload, ensure_ascii=False, sort_keys=True, separators=(",", ":"))
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()


class WorldState4D:
    """Obiektowa fasada silnika stanu: S(x, y, z, t) dla jednego świata."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def ensure(self, timestamp=None):
        return ensure_qbrain_state(self.state, contract=self.contract, timestamp=timestamp)

    def metrics(self):
        return calculate_metrics(self.state.get("species", []), self.state.get("regions", []))

    def snapshot(self, reason="snapshot", timestamp=None):
        return snapshot_world(self.state, reason, timestamp)

    def record_snapshot(self, reason="snapshot", timestamp=None):
        return record_snapshot(self.state, reason, contract=self.contract, timestamp=timestamp)

    def fingerprint(self):
        return state_fingerprint(self.state)

    def timeline(self):
        self.ensure()
        return _sort_timeline(self.state["qbrain"].get("timeline", []))

    def complete_snapshots(self):
        return [e for e in self.timeline() if e.get("kind") == "snapshot" and e.get("complete")]


__all__ = [
    "calculate_metrics", "snapshot_world", "ensure_qbrain_state",
    "record_snapshot", "record_deed_event", "projection_summary",
    "record_projection_decision", "record_analysis", "state_fingerprint",
    "WorldState4D",
]
