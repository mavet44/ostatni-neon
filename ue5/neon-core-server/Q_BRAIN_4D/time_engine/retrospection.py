#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Retrospekcja Q-BRAIN 4D: analiza wcześniejszych stanów świata.

Retrospekcja jest obliczeniowym odpowiednikiem Pierścienia A: czyta oś czasu
wstecz i odpowiada na pytania o przyczyny, błędy i wcześniejsze decyzje.
Wszystkie wyniki retrospekcji dotyczą faktów zaobserwowanych (snapshoty,
czyny, decyzje) i są oznaczone jako ``observed_fact``; wnioski przyczynowe
są hipotezami z jawnie podaną podstawą, nie pewnikami.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_OBSERVED_FACT,
    REGION_ALL_FIELDS,
    REGION_FIELDS,
    merge_contract as _contract,
    region_display as _region_display,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state
from .temporal_state import atto_markers, complete_snapshots, entries_between_generations, replay_history_atto


def linear_slope(points):
    """Nachylenie regresji liniowej dla punktów (t, wartość)."""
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


def _linear_slope(points):
    return linear_slope(points)


def historical_region_slopes(state, contract=None):
    """Trendy pól regionów z historii snapshotów (na pokolenie)."""
    ensure_qbrain_state(state, contract=contract)
    snapshots = complete_snapshots(state, contract=contract)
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
            slopes[name][field] = linear_slope(points)
    return slopes


def _historical_region_slopes(state):
    return historical_region_slopes(state)


def region_history(state, region, contract=None):
    """Historia poziomów regionu ze snapshotów (fakty zaobserwowane)."""
    points = []
    for snapshot in complete_snapshots(state, contract=contract):
        generation = snapshot.get("t", {}).get("generation")
        for item in snapshot.get("space", {}).get("regions", []):
            if item.get("region") == region:
                points.append({
                    "generation": generation,
                    "timestamp": snapshot.get("t", {}).get("timestamp"),
                    "levels": {field: int(item.get(field, 0)) for field in REGION_ALL_FIELDS},
                    "epistemic_status": EPISTEMIC_OBSERVED_FACT,
                })
    return points


def species_history(state, species_name, contract=None):
    """Historia fitness i cech gatunku ze snapshotów."""
    points = []
    for snapshot in complete_snapshots(state, contract=contract):
        generation = snapshot.get("t", {}).get("generation")
        for item in snapshot.get("space", {}).get("species", []):
            if item.get("name") == species_name:
                points.append({
                    "generation": generation,
                    "timestamp": snapshot.get("t", {}).get("timestamp"),
                    "fitness": item.get("fitness"),
                    "traits": list(item.get("traits", [])),
                    "epistemic_status": EPISTEMIC_OBSERVED_FACT,
                })
    return points


def _trend_label(slope):
    if slope is None:
        return "brak danych"
    if slope > 0.05:
        return "rośnie"
    if slope < -0.05:
        return "spada"
    return "stabilny"


def trend_report(state, contract=None):
    """Raport trendów regionów i gatunków z historii (Pierścień A)."""
    contract = _contract(contract)
    slopes = historical_region_slopes(state, contract=contract)
    region_trends = []
    for region in state.get("regions", []):
        name = region.get("region")
        fields = {}
        for field, slope in (slopes.get(name) or {}).items():
            fields[field] = {
                "per_generation": _round(slope) if slope is not None else None,
                "direction": _trend_label(slope),
                "current": int(region.get(field, 0)),
            }
        region_trends.append({
            "region": name,
            "region_pl": _region_display(name, contract),
            "fields": fields,
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    species_trends = []
    for species in state.get("species", []):
        history = species_history(state, species.get("name"), contract=contract)
        points = [(p["generation"], p["fitness"]) for p in history if p["fitness"] is not None]
        slope = linear_slope(points)
        species_trends.append({
            "species": species.get("name"),
            "fitness_current": species.get("fitness"),
            "fitness_per_generation": _round(slope) if slope is not None else None,
            "direction": _trend_label(slope),
            "observations": len(points),
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    strongest = []
    for trend in region_trends:
        for field, data in trend["fields"].items():
            if data["per_generation"] is not None:
                strongest.append({
                    "region": trend["region"],
                    "region_pl": trend["region_pl"],
                    "field": field,
                    "per_generation": data["per_generation"],
                    "direction": data["direction"],
                })
    strongest.sort(key=lambda item: abs(item["per_generation"]), reverse=True)
    return {
        "ok": True,
        "ring": "A_retrospective",
        "current_generation": int(state.get("generation", 0)),
        "regions": region_trends,
        "species": species_trends,
        "strongest_trends": strongest[:8],
        "basis": "kompletne snapshoty osi czasu Q-BRAIN",
    }


def compare_snapshots(before, after):
    """Porównanie dwóch snapshotów: delty metryk, gatunków i regionów."""
    if not before or not after:
        return {"ok": False, "error": "Brak snapshotów do porównania."}
    before_metrics = before.get("metrics", {})
    after_metrics = after.get("metrics", {})
    metric_deltas = {}
    for key in ("mean_fitness", "min_fitness", "leader_gap", "avg_danger",
                "avg_neon_level", "avg_magic_level", "avg_vegetation",
                "seismic_home_risk", "instability", "risk", "utility"):
        if key in before_metrics and key in after_metrics:
            metric_deltas[key] = _round(float(after_metrics[key]) - float(before_metrics[key]))
    before_species = {s.get("name"): s for s in before.get("space", {}).get("species", [])}
    species_deltas = []
    for item in after.get("space", {}).get("species", []):
        previous = before_species.get(item.get("name"))
        if previous:
            species_deltas.append({
                "species": item.get("name"),
                "fitness_before": previous.get("fitness"),
                "fitness_after": item.get("fitness"),
                "delta": _round(float(item.get("fitness", 0)) - float(previous.get("fitness", 0))),
                "new_traits": [t for t in item.get("traits", []) if t not in previous.get("traits", [])],
            })
        else:
            species_deltas.append({
                "species": item.get("name"),
                "fitness_before": None,
                "fitness_after": item.get("fitness"),
                "delta": None,
                "new_traits": list(item.get("traits", [])),
                "appeared": True,
            })
    before_regions = {r.get("region"): r for r in before.get("space", {}).get("regions", [])}
    region_deltas = []
    for item in after.get("space", {}).get("regions", []):
        previous = before_regions.get(item.get("region"))
        if not previous:
            continue
        changes = {}
        for field in REGION_ALL_FIELDS:
            delta = int(item.get(field, 0)) - int(previous.get(field, 0))
            if delta:
                changes[field] = delta
        if changes:
            region_deltas.append({"region": item.get("region"), "changes": changes})
    return {
        "ok": True,
        "generation_before": before.get("t", {}).get("generation"),
        "generation_after": after.get("t", {}).get("generation"),
        "metric_deltas": metric_deltas,
        "species_deltas": species_deltas,
        "region_deltas": region_deltas,
        "epistemic_status": EPISTEMIC_OBSERVED_FACT,
    }


def _causal_hypotheses(state, comparison, window_entries):
    """Hipotezy przyczynowe z porównania snapshotów (oznaczone jako hipotezy)."""
    hypotheses = []
    deltas = comparison.get("metric_deltas", {})
    deeds = [e for e in window_entries if e.get("kind") == "deed_event"]
    events = [e for e in window_entries if e.get("kind") in ("historical_log", "snapshot")]
    if deltas.get("leader_gap", 0) > 0.05:
        hypotheses.append({
            "text": "Przewaga lidera fitness rośnie; hamulec lidera w projekcjach powinien działać silniej.",
            "basis": f"leader_gap zmienił się o {deltas['leader_gap']:+.2f} w oknie retrospekcji",
            "epistemic_status": EPISTEMIC_HYPOTHESIS,
            "confidence": 0.55,
        })
    if deltas.get("min_fitness", 0) < -0.03:
        hypotheses.append({
            "text": "Najsłabszy gatunek traci fitness; ochrona niszy może być niewystarczająca.",
            "basis": f"min_fitness zmienił się o {deltas['min_fitness']:+.2f}",
            "epistemic_status": EPISTEMIC_HYPOTHESIS,
            "confidence": 0.6,
        })
    if deltas.get("avg_danger", 0) > 0.1 and deeds:
        hypotheses.append({
            "text": "Wzrost zagrożenia współwystępuje z czynami graczy w oknie; związek przyczynowy wymaga weryfikacji SCI.",
            "basis": f"{len(deeds)} zdarzeń czynów i delta avg_danger {deltas['avg_danger']:+.2f}",
            "epistemic_status": EPISTEMIC_HYPOTHESIS,
            "confidence": 0.45,
        })
    if deltas.get("seismic_home_risk", 0) > 0.05:
        hypotheses.append({
            "text": "Ryzyko sejsmiczne dla domów rośnie; prognoza sejsmiczna powinna ostrzec admina wcześniej.",
            "basis": f"seismic_home_risk zmienił się o {deltas['seismic_home_risk']:+.2f}",
            "epistemic_status": EPISTEMIC_HYPOTHESIS,
            "confidence": 0.6,
        })
    if not hypotheses:
        hypotheses.append({
            "text": "Brak silnych sygnałów przyczynowych w oknie retrospekcji; świat zmienia się w granicach modelu.",
            "basis": f"{len(events)} wpisów osi czasu w oknie, delty metryk poniżej progów",
            "epistemic_status": EPISTEMIC_HYPOTHESIS,
            "confidence": 0.5,
        })
    return hypotheses


def retrospection_report(state, generations_back=5, contract=None):
    """Pełny raport Pierścienia A: trendy, porównanie, decyzje, błędy, hipotezy."""
    contract = _contract(contract)
    snapshots = complete_snapshots(state, contract=contract)
    current_generation = int(state.get("generation", 0))
    window_from = max(0, current_generation - int(generations_back))
    window_entries = entries_between_generations(state, window_from, current_generation, contract=contract)
    comparison = {"ok": False, "error": "Za mało kompletnych snapshotów do porównania."}
    if len(snapshots) >= 2:
        after = snapshots[-1]
        before = snapshots[0]
        for candidate in snapshots:
            if int(candidate.get("t", {}).get("generation", 0)) <= window_from:
                before = candidate
        if before is not after:
            comparison = compare_snapshots(before, after)
    qbrain = state.get("qbrain") if isinstance(state.get("qbrain"), dict) else {}
    decisions = [
        copy.deepcopy(d) for d in qbrain.get("decision_log", [])
        if window_from <= int(d.get("generation", current_generation)) <= current_generation
    ]
    responsibility = state.get("responsibility") if isinstance(state.get("responsibility"), dict) else {}
    errors = [
        copy.deepcopy(e) for e in responsibility.get("errors", [])
        if isinstance(e, dict)
    ]
    sci = state.get("sci") if isinstance(state.get("sci"), dict) else {}
    sci_errors = [copy.deepcopy(e) for e in sci.get("error_log", []) if isinstance(e, dict)]
    self_critique = state.get("self_critique") or {}
    return {
        "ok": True,
        "ring": "A_retrospective",
        "rotation": "przeciwny do Pierścienia B (reprezentacja obliczeniowa analizy przeszłości, nie cofanie czasu)",
        "current_generation": current_generation,
        "window": {"generation_from": window_from, "generation_to": current_generation},
        "trends": trend_report(state, contract=contract),
        "comparison": comparison,
        "window_entries": len(window_entries),
        "deed_events": [e for e in window_entries if e.get("kind") == "deed_event"],
        "past_decisions": decisions,
        "responsibility_errors": errors[-8:],
        "sci_errors": sci_errors[-8:],
        "last_self_critique": {
            "chosen": self_critique.get("chosen"),
            "reason": self_critique.get("reason"),
            "generation": self_critique.get("generation"),
        },
        "causal_hypotheses": _causal_hypotheses(state, comparison if comparison.get("ok") else {}, window_entries),
        "atto_markers": atto_markers(state, contract=contract),
        "atto_replay": replay_history_atto(state, contract=contract),
        "epistemic_note": "Snapshoty i czyny są faktami zaobserwowanymi; hipotezy przyczynowe wymagają weryfikacji SCI przed decyzją.",
    }


def past_projection_accuracy(state, contract=None):
    """Trafność dawnych projekcji: księga odpowiedzialności + dziennik decyzji."""
    responsibility = state.get("responsibility") if isinstance(state.get("responsibility"), dict) else {}
    stats = responsibility.get("projection_stats") or {}
    qbrain = state.get("qbrain") if isinstance(state.get("qbrain"), dict) else {}
    decisions = qbrain.get("decision_log", [])
    evaluated = [
        e for e in responsibility.get("ledger", [])
        if isinstance(e, dict) and e.get("status") in ("evaluated", "corrected")
    ]
    return {
        "ok": True,
        "projection_stats": copy.deepcopy(stats),
        "mean_abs_error": stats.get("mean_abs_error"),
        "samples": stats.get("samples", 0),
        "qbrain_decisions_recorded": len(decisions),
        "responsibility_decisions_evaluated": len(evaluated),
        "basis": "Algorithmic Responsibility: oczekiwane vs rzeczywiste skutki decyzji",
        "epistemic_status": EPISTEMIC_OBSERVED_FACT,
    }


class Retrospection:
    """Obiektowy Pierścień A: analiza przeszłości świata."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def report(self, generations_back=5):
        return retrospection_report(self.state, generations_back=generations_back, contract=self.contract)

    def trends(self):
        return trend_report(self.state, contract=self.contract)

    def region_history(self, region):
        return region_history(self.state, region, contract=self.contract)

    def species_history(self, species_name):
        return species_history(self.state, species_name, contract=self.contract)

    def accuracy(self):
        return past_projection_accuracy(self.state, contract=self.contract)


__all__ = [
    "linear_slope", "historical_region_slopes", "region_history",
    "species_history", "trend_report", "compare_snapshots",
    "retrospection_report", "past_projection_accuracy", "Retrospection",
]
