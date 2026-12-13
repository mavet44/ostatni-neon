#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Jądro Q-BRAIN 4D: orkiestracja cyklu poznawczego NEON-a (v1.0).

Cykl poznawczy zintegrowanej architektury:
percepcja (stan S(x,y,z,t) + sygnały sieci) -> pamięć (krótko-, długo-,
przestrzenna, epizodyczna i kontrfaktyczna) -> retrospekcja (Pierścień A)
-> projekcja i prognoza (Pierścień B) -> kula obliczeniowa (integracja)
-> metapoznanie (generator/krytyk/weryfikator/rewizja + dziennik
epistemiczny) -> konsekwencje (księga odpowiedzialności) -> wizualizacja.

Zasada fundamentalna: geometria musi mieć funkcję, czas musi mieć formalną
definicję, a inteligencja musi być oceniana na podstawie mierzalnych
wyników. Q-BRAIN 4D jest autorską koncepcją eksperymentalną gry — nie
potwierdzoną teorią fizyczną ani modelem ludzkiego mózgu.
"""

from __future__ import annotations

import copy

from ..geometry.rings import rings_state
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.long_term import LongTermMemory
from ..memory.short_term import ShortTermMemory
from ..memory.spatial_memory import SpatialMemory
from ..metacognition.revision import run_metacognition_cycle
from ..neural_network.connections import run_network
from ..responsibility.consequence_tracker import ConsequenceTracker
from ..time_engine.prediction import forecast, project_variants, simulate_deed, species_region_affinity
from ..time_engine.retrospection import past_projection_accuracy, retrospection_report
from ..time_engine.temporal_state import timeline_view
from ..visualization.spatial_interface import build_visualization, visualization_summary
from .coordinate_system import (
    FUNDAMENTAL_PRINCIPLE,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    SCIENTIFIC_STATUS,
    VERSION_PLAN,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from .state_engine import (
    WorldState4D,
    calculate_metrics,
    ensure_qbrain_state,
    projection_summary,
    record_analysis,
    record_projection_decision,
    record_snapshot,
    snapshot_world,
    state_fingerprint,
)

PACKAGE_STRUCTURE = {
    "core": ["brain_core.py", "state_engine.py", "coordinate_system.py"],
    "geometry": ["sphere.py", "rings.py", "spatial_nodes.py"],
    "neural_network": ["neurons.py", "connections.py", "activation.py"],
    "time_engine": ["temporal_state.py", "retrospection.py", "prediction.py"],
    "memory": ["short_term.py", "long_term.py", "spatial_memory.py", "episodic_memory.py"],
    "metacognition": ["generator.py", "critic.py", "verifier.py", "revision.py"],
    "responsibility": ["consequence_tracker.py"],
    "visualization": ["spatial_interface.py"],
    "experiments": ["benchmarks.py", "results.py"],
}


def package_info():
    """Informacje o pakiecie Q_BRAIN_4D: struktura, wersje, zasady."""
    return {
        "model": MODEL_NAME,
        "release": MODEL_RELEASE,
        "definition": MODEL_DEFINITION,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "version_plan": copy.deepcopy(VERSION_PLAN),
        "structure": copy.deepcopy(PACKAGE_STRUCTURE),
        "current_implementation": "v1.0 — zintegrowana architektura",
        "representation": "Q = (x, y, z, t); t jest indeksem stanu (zmienna obliczeniowa)",
        "rings": "Pierścień A retrospektywny (XY) i Pierścień B prospektywny (XZ) obracają się w przeciwnych kierunkach; obrót jest reprezentacją obliczeniową",
        "memory_policy": "fakty zaobserwowane oddzielone od predykcji, hipotez, symulacji i kontrfaktyków",
    }


class QBRAINCore:
    """Jądro poznawcze NEON-a: kula + pierścienie + sieć + pamięć + metapoznanie."""

    def __init__(self, contract=None):
        self.contract = _contract(contract)

    # -- percepcja ---------------------------------------------------------
    def perceive(self, state, forecast_result=None):
        """Percepcja bieżącego t: snapshot, metryki, sygnały i sieć neuronów."""
        ensure_qbrain_state(state, contract=self.contract)
        snapshot = snapshot_world(state, "perception")
        metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
        network, activations, signals = run_network(
            state, forecast=forecast_result, affinity_fn=species_region_affinity)
        return {
            "snapshot": snapshot,
            "metrics": metrics,
            "signals": {
                "systems": {k: v.as_dict() for k, v in (signals.get("systems") or {}).items()},
                "generation": signals.get("generation"),
            },
            "network": network,
            "activations": activations,
            "network_summary": network.summary(),
            "fingerprint": state_fingerprint(state),
        }

    # -- pamięć ------------------------------------------------------------
    def remember(self, state, projection=None, forecast_result=None, retrospection=None):
        """Aktualizuje wszystkie warstwy pamięci z rozdzielonymi statusami."""
        short_term = ShortTermMemory(state, contract=self.contract)
        observations = short_term.observe(forecast=forecast_result)
        long_term = LongTermMemory(state, contract=self.contract)
        long_term.learn_from_world()
        long_term.learn_from_errors()
        if retrospection:
            long_term.learn_from_retrospection(retrospection)
        spatial = SpatialMemory(state, contract=self.contract)
        spatial.update_from_world(forecast=forecast_result)
        episodic = EpisodicMemory(state, contract=self.contract)
        episodic.record_world_episodes()
        counterfactual = CounterfactualMemory(state, contract=self.contract)
        counterfactual_added = []
        if projection:
            counterfactual_added = counterfactual.record_projection_counterfactuals(projection)
        return {
            "short_term": short_term.summary(),
            "observations_recorded": len(observations),
            "long_term": long_term.summary(),
            "spatial": spatial.summary(),
            "episodic": episodic.summary(),
            "counterfactual": counterfactual.summary(),
            "counterfactual_added": len(counterfactual_added),
            "counterfactual_evaluation": counterfactual.evaluate_counterfactuals(),
        }

    # -- projekcja / prognoza / symulacja czynu -----------------------------
    def project(self, state, generations=5, variant_indices=None, current_date=None):
        return project_variants(
            state, generations=generations, variant_indices=variant_indices,
            contract=self.contract, current_date=current_date)

    def forecast(self, state, horizon_generations=5, horizon_days=7, current_date=None):
        return forecast(
            state, horizon_generations=horizon_generations, horizon_days=horizon_days,
            contract=self.contract, current_date=current_date)

    def simulate_deed(self, state, player, deed, region=None, generations=5,
                      current_morality=None, current_date=None, record_counterfactual=False):
        simulation = simulate_deed(
            state, player, deed, region=region, generations=generations,
            current_morality=current_morality, contract=self.contract, current_date=current_date)
        if record_counterfactual:
            CounterfactualMemory(state, contract=self.contract).record_deed_counterfactual(simulation)
        return simulation

    def timeline(self, state, limit=80):
        return timeline_view(state, limit=limit, contract=self.contract)

    # -- cykl poznawczy -----------------------------------------------------
    def cognitive_cycle(self, state, generations=5, record=False, current_date=None):
        """Pełny cykl poznawczy v1.0.

        Przy ``record=False`` cykl pracuje na kopii stanu (pamięć, dziennik
        epistemiczny i księga nie zmieniają świata); przy ``record=True``
        zapisuje pamięć, snapshot, decyzję projekcji i konsekwencje w stanie.
        """
        working = state if record else copy.deepcopy(state)
        ensure_qbrain_state(working, contract=self.contract)
        perception = self.perceive(working)
        retrospection = retrospection_report(working, contract=self.contract)
        projection = self.project(working, generations=generations, current_date=current_date)
        forecast_result = self.forecast(
            working, horizon_generations=generations, current_date=current_date)
        perception = self.perceive(working, forecast_result=forecast_result)
        memory = self.remember(
            working, projection=projection, forecast_result=forecast_result,
            retrospection=retrospection)
        sphere, integration = build_sphere(
            working, forecast=forecast_result, projection=projection,
            retrospection=retrospection, affinity_fn=species_region_affinity)
        rings = rings_state(
            working, projection=projection, forecast=forecast_result,
            contract=self.contract, center=sphere.center)
        metacognition = run_metacognition_cycle(
            working, projection=projection, forecast=forecast_result,
            retrospection=retrospection,
            network_summary=perception["network_summary"],
            contract=self.contract,
            register_responsibility=record)
        tracker = ConsequenceTracker(working, contract=self.contract)
        consequence = None
        if record:
            record_snapshot(working, "cognitive_cycle", contract=self.contract)
            record_projection_decision(
                working, projection,
                projection["recommended_variant"]["index"],
                int(working.get("generation", 0)) + 1)
            record_analysis(working, "forecast", forecast_result)
            consequence = tracker.track_projection_decision(
                projection, metacognition=metacognition)
            working["qbrain"]["sphere"] = {
                "center": sphere.center.as_dict(),
                "radius_m": sphere.radius,
                "history": copy.deepcopy(sphere.history),
            }
            working["qbrain"]["rings"] = {
                "angles_at_current_t": rings["angles_at_current_t"],
                "ring_a_markers": len(rings["ring_a"]["markers"]),
                "ring_b_markers": len(rings["ring_b"]["markers"]),
            }
            working["qbrain"]["neural_network"] = perception["network"].as_dict()
        visualization = build_visualization(
            working, projection=projection, forecast=forecast_result, contract=self.contract)
        report = {
            "ok": True,
            "model": MODEL_NAME,
            "release": MODEL_RELEASE,
            "recorded": bool(record),
            "generation": int(working.get("generation", 0)),
            "timestamp": _now_iso(),
            "perception": {
                "metrics": perception["metrics"],
                "network_summary": perception["network_summary"],
                "fingerprint": perception["fingerprint"],
            },
            "memory": memory,
            "retrospection": {
                "comparison": retrospection.get("comparison"),
                "causal_hypotheses": retrospection.get("causal_hypotheses"),
                "past_projection_accuracy": past_projection_accuracy(working, contract=self.contract),
            },
            "projection": projection_summary(projection),
            "scenario_probabilities": projection.get("scenario_probabilities"),
            "forecast": {
                "recommended_variant": forecast_result.get("recommended_variant"),
                "highest_seismic_risk": forecast_result.get("highest_seismic_risk"),
                "dominant_weather": (forecast_result.get("weather") or {}).get("dominant_weather"),
                "species_migrations": forecast_result.get("species_migrations"),
            },
            "sphere": {
                "center": sphere.center.as_dict(),
                "radius_m": sphere.radius,
                "shells": sphere.shells(),
                "integration": integration,
            },
            "rings": {
                "perpendicular": rings["perpendicular"],
                "counter_rotating": rings["counter_rotating"],
                "angles_at_current_t": rings["angles_at_current_t"],
                "ring_a_markers": len(rings["ring_a"]["markers"]),
                "ring_b_markers": len(rings["ring_b"]["markers"]),
            },
            "metacognition": {
                "claims_generated": metacognition.get("claims_generated"),
                "verdict_counts": metacognition.get("verdict_counts"),
                "self_criticism_sentence": metacognition.get("self_criticism_sentence"),
                "epistemic_journal": metacognition.get("epistemic_journal"),
            },
            "consequence_decision": consequence,
            "visualization_summary": visualization_summary(visualization),
            "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
            "scientific_status": SCIENTIFIC_STATUS,
        }
        if record:
            working["qbrain"]["last_cognitive_cycle"] = {
                "timestamp": report["timestamp"],
                "generation": report["generation"],
                "projection": report["projection"],
                "metacognition": report["metacognition"],
                "consequence_decision_id": (consequence or {}).get("id"),
            }
        return report

    def admin_text(self, state):
        return admin_text(state, contract=self.contract)


def admin_text(state, contract=None):
    """Krótki raport Q-BRAIN dla czatu admina (zgodność z dotychczasowym API)."""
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


def cognitive_cycle(state, generations=5, record=False, contract=None, current_date=None):
    return QBRAINCore(contract=contract).cognitive_cycle(
        state, generations=generations, record=record, current_date=current_date)


__all__ = ["QBRAINCore", "admin_text", "cognitive_cycle", "package_info", "PACKAGE_STRUCTURE"]
