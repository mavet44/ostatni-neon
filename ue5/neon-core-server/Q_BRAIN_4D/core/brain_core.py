#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Jądro Q-BRAIN 4D: kanoniczny cykl poznawczy NEON-a (v1.0, Q-BRAIN C).

Kanoniczny przepływ przetwarzania Wiktora:

WEJŚCIE INFORMACYJNE (dane, obserwacje, sygnały)
→ Q-BRAIN CORE (przestrzenna reprezentacja i integracja)
→ RETROSPEKCJA (historia i pamięć)
→ PROSPEKCJA (predykcja i symulacja)
→ SELF-CRITICAL ENGINE (weryfikacja, korekta, odpowiedzialność)
→ WYNIK / DZIAŁANIE (aktualizacja stanu i pamięci)

Każdy etap jest jawnym krokiem cyklu z wejściem i wyjściem. Etapy są
zdarzeniami silnika atto: silnik przeskakuje do następnej funkcji etapu,
wykonuje ją w całości i aktualizuje stan makro. SELF-CRITICAL ENGINE łączy
metapoznanie (Generator/Krytyk/Weryfikator/Rewizja) z księgą
odpowiedzialności i wspólnym dziennikiem epistemicznym SCI METASeed.
Wynik aktualizuje stan i wszystkie warstwy pamięci, w tym kontrfaktyczną
(scenariusze prospekcji zapisywane jako niezaobserwowane).

Zasada fundamentalna: geometria musi mieć funkcję, czas musi mieć formalną
definicję, a inteligencja musi być oceniana na podstawie mierzalnych
wyników. Q-BRAIN nie ufa samemu sobie. Bieżąca implementacja to Q-BRAIN C
(CPU/GPU/RAM, klasyczne algorytmy) — punkt startowy projektu; Q-BRAIN Q jest
torzem badawczym wymagającym sprzętu kwantowego, a Q-BRAIN H deleguje
operacje do Q wyłącznie po benchmarkowym wykazaniu przewagi. Wirtualna skala
Plancka i atto-czas są parametrami symulacji gry, nie fizyką.
"""

from __future__ import annotations

import copy

from ..geometry.qpy_control import qpy_control_context
from ..geometry.rings import rings_state
from ..geometry.spatial_nodes import spatial_graph
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.long_term import LongTermMemory
from ..memory.short_term import ShortTermMemory
from ..memory.spatial_memory import SpatialMemory
from ..metacognition.revision import SELF_CRITICAL_PRINCIPLE, run_metacognition_cycle
from ..neural_network.connections import run_network
from ..responsibility.consequence_tracker import ConsequenceTracker
from ..time_engine.atto_engine import QBRAIN_STAGE_ORDER, AttoEngine
from ..time_engine.prediction import (
    forecast,
    project_emergent_pressure,
    project_variants,
    simulate_deed,
    species_region_affinity,
)
from ..time_engine.retrospection import past_projection_accuracy, retrospection_report
from ..time_engine.temporal_state import DualClock, dual_clock_context, timeline_view
from ..visualization.spatial_interface import build_visualization, visualization_summary
from .coordinate_system import (
    FUNDAMENTAL_PRINCIPLE,
    IMPLEMENTED_VARIANT,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    QUANTUM_STATUS,
    SCIENTIFIC_STATUS,
    VARIANT_PLAN,
    VERSION_PLAN,
    coordinate_model,
    game_scale,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
    virtual_planck_scale,
)
from .entropy import entropy_prediction_context, entropy_summary, measure_and_control_entropy, measure_entropy
from .quantum_interface import HybridBackend, backend_status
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
    "core": ["brain_core.py", "state_engine.py", "coordinate_system.py", "entropy.py", "quantum_interface.py"],
    "geometry": ["sphere.py", "rings.py", "spatial_nodes.py", "qpy_control.py"],
    "neural_network": ["neurons.py", "connections.py", "activation.py"],
    "time_engine": ["temporal_state.py", "retrospection.py", "prediction.py", "atto_engine.py"],
    "memory": ["short_term.py", "long_term.py", "spatial_memory.py", "episodic_memory.py"],
    "metacognition": ["generator.py", "critic.py", "verifier.py", "revision.py"],
    "responsibility": ["consequence_tracker.py"],
    "visualization": ["spatial_interface.py"],
    "experiments": ["benchmarks.py", "results.py"],
}

def _qpy_summary(result):
    result = result or {}
    return {
        "program_id": result.get("program_id"),
        "object_count": len(result.get("objects") or []),
        "link_count": len(result.get("links") or []),
        "control": result.get("control"),
        "gate_outputs": [o for o in (result.get("outputs") or []) if o.get("object_type") == "Gate"],
        "principle": result.get("principle"),
    }


CANONICAL_FLOW_STAGES = [
    {"name": "WEJŚCIE INFORMACYJNE", "description_pl": "dane, obserwacje, sygnały"},
    {"name": "Q-BRAIN CORE", "description_pl": "przestrzenna reprezentacja i integracja"},
    {"name": "RETROSPEKCJA", "description_pl": "historia i pamięć"},
    {"name": "PROSPEKCJA", "description_pl": "predykcja i symulacja"},
    {"name": "SELF-CRITICAL ENGINE", "description_pl": "weryfikacja, korekta, odpowiedzialność"},
    {"name": "WYNIK / DZIAŁANIE", "description_pl": "aktualizacja stanu i pamięci"},
]


def package_info():
    """Informacje o pakiecie Q_BRAIN_4D: struktura, wersje, zasady, warianty."""
    return {
        "model": MODEL_NAME,
        "release": MODEL_RELEASE,
        "implemented_variant": IMPLEMENTED_VARIANT,
        "definition": MODEL_DEFINITION,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "self_critical_principle": SELF_CRITICAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "version_plan": copy.deepcopy(VERSION_PLAN),
        "variant_plan": copy.deepcopy(VARIANT_PLAN),
        "quantum_status": QUANTUM_STATUS,
        "structure": copy.deepcopy(PACKAGE_STRUCTURE),
        "current_implementation": "v1.0 — zintegrowana architektura Q-BRAIN C",
        "canonical_flow": copy.deepcopy(CANONICAL_FLOW_STAGES),
        "representation": "Q = (x, y, z, t); t jest indeksem stanu (zmienna obliczeniowa)",
        "game_scale": game_scale(),
        "virtual_planck_scale": virtual_planck_scale(),
        "dual_clock": "makro-czas 1/30 s (dzień/noc) + atto-czas obliczeniowy z przeskakiwaniem do działań/funkcji",
        "rings": "Pierścień A retrospektywny (XY) i Pierścień B prospektywny (XZ) obracają się w przeciwnych kierunkach; obrót jest reprezentacją obliczeniową",
        "memory_policy": "fakty zaobserwowane oddzielone od predykcji, hipotez, symulacji i kontrfaktyków",
        "qpy_control": "QPY SPATIAL jest językiem sterowania: obiekty przestrzenne są strukturami danych i operatorami obliczeniowymi (geometria = program)",
        "visualization_reference": "świetlista kula-mózg, dwa pierścienie, strumienie danych, neonowy błękit i złoto na ciemnym tle obwodów",
    }


class QBRAINCore:
    """Jądro poznawcze NEON-a: kanoniczny cykl Q-BRAIN w atto-czasie."""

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
    def remember(self, state, projection=None, forecast_result=None, retrospection=None,
                 deed_simulation=None):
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
        deed_counterfactual = None
        if deed_simulation:
            deed_counterfactual = counterfactual.record_deed_counterfactual(deed_simulation)
        return {
            "short_term": short_term.summary(),
            "observations_recorded": len(observations),
            "long_term": long_term.summary(),
            "spatial": spatial.summary(),
            "episodic": episodic.summary(),
            "counterfactual": counterfactual.summary(),
            "counterfactual_added": len(counterfactual_added),
            "deed_counterfactual_recorded": bool(deed_counterfactual),
            "counterfactual_evaluation": counterfactual.evaluate_counterfactuals(),
        }

    def memory_read_summary(self, state):
        """Odczyt pamięci przed zapisem (etap RETROSPEKCJA)."""
        return {
            "short_term": ShortTermMemory(state, contract=self.contract).summary(),
            "long_term": LongTermMemory(state, contract=self.contract).summary(),
            "spatial": SpatialMemory(state, contract=self.contract).summary(),
            "episodic": EpisodicMemory(state, contract=self.contract).summary(),
            "counterfactual": CounterfactualMemory(state, contract=self.contract).summary(),
        }

    # -- projekcja / prognoza / symulacja czynu -----------------------------
    def project(self, state, generations=5, variant_indices=None, current_date=None,
                execution_mode="atto", input_signals=None):
        return project_variants(
            state, generations=generations, variant_indices=variant_indices,
            contract=self.contract, current_date=current_date,
            execution_mode=execution_mode, input_signals=input_signals)

    def forecast(self, state, horizon_generations=5, horizon_days=7, current_date=None,
                 execution_mode="atto", input_signals=None):
        return forecast(
            state, horizon_generations=horizon_generations, horizon_days=horizon_days,
            contract=self.contract, current_date=current_date,
            execution_mode=execution_mode, input_signals=input_signals)

    def simulate_deed(self, state, player, deed, region=None, generations=5,
                      current_morality=None, current_date=None, record_counterfactual=False,
                      execution_mode="atto"):
        simulation = simulate_deed(
            state, player, deed, region=region, generations=generations,
            current_morality=current_morality, contract=self.contract, current_date=current_date,
            execution_mode=execution_mode)
        if record_counterfactual:
            CounterfactualMemory(state, contract=self.contract).record_deed_counterfactual(simulation)
        return simulation

    def timeline(self, state, limit=80):
        return timeline_view(state, limit=limit, contract=self.contract)

    # -- etapy kanonicznego przepływu ---------------------------------------
    def input_information(self, state, input_signals=None):
        """Etap 1: dane, obserwacje i sygnały świata (czyn, pogoda, emergencja)."""
        ensure_qbrain_state(state, contract=self.contract)
        signals = copy.deepcopy(input_signals or {})
        deed = signals.get("deed") or signals.get("player_deed")
        weather = signals.get("weather") or signals.get("weather_event")
        emergent_event = signals.get("emergent_event") or signals.get("emergent")
        if weather is None:
            event = state.get("event") or {}
            if event.get("title"):
                weather = {"title": event.get("title"), "region": event.get("region"), "source": "world_event"}
        if emergent_event is None:
            chains = ((state.get("emergent") or {}).get("active_chains") or [])
            if chains:
                emergent_event = copy.deepcopy(chains[0])
        normalized = {
            "deed": deed,
            "weather": weather,
            "emergent_event": emergent_event,
            "observations": signals.get("observations") or [],
            "extra_claims": signals.get("extra_claims") or [],
            "raw": signals,
        }
        input_refs = []
        if deed:
            input_refs.append("input:deed")
        if weather:
            input_refs.append("input:weather")
        if emergent_event:
            input_refs.append("input:emergent_event")
        return {
            "status": "ok",
            "input": {"generation": int(state.get("generation", 0)), "fingerprint": state_fingerprint(state)},
            "output": {
                "signals": normalized,
                "input_refs": input_refs,
                "signal_count": len(input_refs),
                "deed": deed,
                "weather": weather,
                "emergent_event": emergent_event,
            },
            "signals": normalized,
        }

    def qbrain_core_stage(self, state, input_output):
        """Etap 2: przestrzenna reprezentacja Q=(x,y,z,t) i integracja kuli."""
        perception = self.perceive(state)
        activations = list((perception.get("activations") or {}).values())
        entropy_measurement = measure_entropy(state, activations=activations)
        graph = spatial_graph(state, include_qpy=True, include_planck_grid=True)
        sphere, integration = build_sphere(state, affinity_fn=species_region_affinity)
        qpy = qpy_control_context(state, input_signals=input_output.get("signals"), entropy={"measurement": entropy_measurement})
        clock_context = dual_clock_context(state, contract=self.contract)
        return {
            "status": "ok",
            "input": {"input_refs": input_output.get("output", {}).get("input_refs", [])},
            "output": {
                "metrics": perception["metrics"],
                "network_summary": perception["network_summary"],
                "coordinate_model": coordinate_model(),
                "game_scale": game_scale(),
                "virtual_planck_scale": virtual_planck_scale(),
                "dual_clock": clock_context,
                "spatial_graph": {
                    "node_count": graph.get("node_count"),
                    "edge_count": graph.get("edge_count"),
                    "planck_grid_node_count": graph.get("planck_grid_node_count"),
                    "planck_grid_edge_count": graph.get("planck_grid_edge_count"),
                    "qpy_node_count": graph.get("qpy_node_count"),
                },
                "sphere": {"center": sphere.center.as_dict(), "radius_m": sphere.radius, "integration": integration},
                "entropy_measurement": entropy_measurement,
                "qpy_control": _qpy_summary(qpy),
            },
            "perception": perception,
            "sphere": sphere,
            "sphere_integration": integration,
            "spatial_graph": graph,
            "entropy_measurement": entropy_measurement,
            "qpy_control": qpy,
        }

    def retrospection_stage(self, state, core_output):
        """Etap 3: historia Pierścienia A i odczyt pamięci."""
        retrospection = retrospection_report(state, contract=self.contract)
        memory_read = self.memory_read_summary(state)
        return {
            "status": "ok",
            "input": {"metrics": core_output.get("output", {}).get("metrics")},
            "output": {
                "comparison": retrospection.get("comparison"),
                "causal_hypotheses": retrospection.get("causal_hypotheses"),
                "trends": retrospection.get("trends"),
                "past_projection_accuracy": past_projection_accuracy(state, contract=self.contract),
                "atto_markers": retrospection.get("atto_markers"),
                "atto_replay": retrospection.get("atto_replay"),
                "memory_read": memory_read,
            },
            "retrospection": retrospection,
            "memory_read": memory_read,
        }

    def prospection_stage(self, state, input_output, core_output, generations=5,
                          current_date=None, execution_mode="atto"):
        """Etap 4: predykcja Pierścienia B, scenariusze, backend C/Q/H, entropia."""
        signals = input_output.get("signals") or {}
        activations = list(((core_output.get("perception") or {}).get("activations") or {}).values())
        entropy_context = entropy_prediction_context(state, activations=activations)
        projection = self.project(
            state, generations=generations, current_date=current_date,
            execution_mode=execution_mode, input_signals=signals)
        forecast_result = self.forecast(
            state, horizon_generations=generations, current_date=current_date,
            execution_mode=execution_mode, input_signals=signals)
        deed_simulation = None
        deed = signals.get("deed")
        if isinstance(deed, dict) and deed.get("deed"):
            deed_simulation = self.simulate_deed(
                state, deed.get("player", "Marcus"), deed.get("deed"), region=deed.get("region"),
                generations=generations, current_morality=deed.get("morality"),
                current_date=current_date, execution_mode=execution_mode)
        emergent_pressure = project_emergent_pressure(state, projection=projection, horizon_generations=generations)
        sphere, integration = build_sphere(
            state, forecast=forecast_result, projection=projection,
            retrospection=None, affinity_fn=species_region_affinity)
        rings = rings_state(
            state, projection=projection, forecast=forecast_result,
            contract=self.contract, center=sphere.center)
        hybrid = HybridBackend()
        scenarios = []
        for variant in projection.get("variants", []):
            points = variant.get("points") or []
            scenarios.append({
                "index": variant.get("index"),
                "name": variant.get("name"),
                "decision_score": variant.get("decision_score"),
                "max_risk": variant.get("max_risk"),
                "terminal_risk": variant.get("terminal_risk", variant.get("max_risk", 0.0)),
                "avg_uncertainty": variant.get("avg_uncertainty", (sum(float(p.get("uncertainty", 0.0)) for p in points) / len(points)) if points else 0.25),
                "rejected": bool(variant.get("rejected")),
            })
        backend_search = hybrid.search_scenarios(scenarios)
        backend_comparison = backend_search.hybrid_decision or hybrid.compare_operation("search_scenarios", scenarios=scenarios)
        return {
            "status": "ok",
            "input": {"input_refs": input_output.get("output", {}).get("input_refs", []), "entropy_mode": entropy_context.get("mode")},
            "output": {
                "projection": projection_summary(projection),
                "scenario_probabilities": projection.get("scenario_probabilities"),
                "scenario_temperature": projection.get("scenario_temperature"),
                "forecast": {
                    "recommended_variant": forecast_result.get("recommended_variant"),
                    "highest_seismic_risk": forecast_result.get("highest_seismic_risk"),
                    "dominant_weather": (forecast_result.get("weather") or {}).get("dominant_weather"),
                    "species_migrations": forecast_result.get("species_migrations"),
                },
                "deed_simulation": deed_simulation,
                "emergent_pressure": emergent_pressure,
                "entropy": projection.get("entropy") or entropy_context,
                "qpy_control": projection.get("qpy_control"),
                "atto_execution": projection.get("atto_execution"),
                "backend": {
                    "status": backend_status(),
                    "search_scenarios": backend_search.as_dict(),
                    "comparison": backend_comparison,
                },
                "sphere_integration": integration,
                "rings": {
                    "perpendicular": rings.get("perpendicular"),
                    "counter_rotating": rings.get("counter_rotating"),
                    "angles_at_current_t": rings.get("angles_at_current_t"),
                    "ring_a_markers": len((rings.get("ring_a") or {}).get("markers") or []),
                    "ring_b_markers": len((rings.get("ring_b") or {}).get("markers") or []),
                },
            },
            "projection": projection,
            "forecast": forecast_result,
            "deed_simulation": deed_simulation,
            "emergent_pressure": emergent_pressure,
            "entropy_context": projection.get("entropy") or entropy_context,
            "qpy_control": projection.get("qpy_control"),
            "backend_comparison": backend_comparison,
            "backend_search": backend_search.as_dict(),
            "sphere": sphere,
            "sphere_integration": integration,
            "rings": rings,
        }

    def self_critical_stage(self, state, input_output, retrospection_output, prospection_output,
                            record=False, extra_claims=None):
        """Etap 5: weryfikacja, korekta, odpowiedzialność i bramka działania."""
        tracker = ConsequenceTracker(state, contract=self.contract)
        due_evaluation = None
        if record:
            due_evaluation = tracker.evaluate_due(force_all=False)
        prediction_error = tracker.confidence_calibration()
        signals = input_output.get("signals") or {}
        claims = list(extra_claims or []) + list(signals.get("extra_claims") or [])
        metacognition = run_metacognition_cycle(
            state,
            projection=prospection_output.get("projection"),
            forecast=prospection_output.get("forecast"),
            retrospection=retrospection_output.get("retrospection"),
            network_summary=None,
            contract=self.contract,
            register_responsibility=record,
            input_signals=signals,
            rings=prospection_output.get("rings"),
            entropy=prospection_output.get("entropy_context"),
            backend_comparison=prospection_output.get("backend_comparison"),
            extra_claims=claims,
            qpy_control=prospection_output.get("qpy_control"),
            prediction_error=prediction_error,
        )
        return {
            "status": "ok",
            "input": {
                "projection": projection_summary(prospection_output.get("projection") or {}),
                "due_evaluation": due_evaluation,
                "prediction_error_calibration": prediction_error,
            },
            "output": {
                "claims_generated": metacognition.get("claims_generated"),
                "verdict_counts": metacognition.get("verdict_counts"),
                "self_criticism_sentence": metacognition.get("self_criticism_sentence"),
                "meta_assessment": metacognition.get("meta_assessment"),
                "action_gate": metacognition.get("action_gate"),
                "epistemic_journal": metacognition.get("epistemic_journal"),
                "shared_epistemic_journal": metacognition.get("shared_epistemic_journal"),
                "ring_analysis": metacognition.get("ring_analysis"),
            },
            "metacognition": metacognition,
            "action_gate": metacognition.get("action_gate"),
            "due_evaluation": due_evaluation,
            "prediction_error": prediction_error,
        }

    def result_action_stage(self, state, input_output, core_output, retrospection_output,
                            prospection_output, self_critical_output, record=False):
        """Etap 6: aktualizacja stanu i pamięci; działanie tylko po bramce."""
        projection = prospection_output.get("projection") or {}
        forecast_result = prospection_output.get("forecast") or {}
        gate = self_critical_output.get("action_gate") or {}
        allow_action = bool(gate.get("allow_action", True))
        memory = self.remember(
            state, projection=projection, forecast_result=forecast_result,
            retrospection=retrospection_output.get("retrospection"),
            deed_simulation=prospection_output.get("deed_simulation"))
        tracker = ConsequenceTracker(state, contract=self.contract)
        consequence = None
        entropy_decision = None
        backend_decision = None
        deed_consequence = None
        blocked_reason = None
        if record and allow_action:
            record_snapshot(state, "cognitive_cycle", contract=self.contract)
            record_projection_decision(
                state, projection,
                projection["recommended_variant"]["index"],
                int(state.get("generation", 0)) + 1)
            record_analysis(state, "forecast", forecast_result)
            consequence = tracker.track_projection_decision(
                projection, metacognition=self_critical_output.get("metacognition"))
            entropy_control = measure_and_control_entropy(
                state,
                activations=list(((core_output.get("perception") or {}).get("activations") or {}).values()),
                projection=projection, forecast=forecast_result,
                record=True, register_decision=True, contract=self.contract)
            entropy_decision = entropy_control.get("decision_id")
            backend_comparison = prospection_output.get("backend_comparison") or {}
            backend_entry = tracker.track_backend_delegation_decision(
                "search_scenarios", backend_comparison, prospection_output.get("backend_search"))
            backend_decision = (backend_entry or {}).get("id")
            if prospection_output.get("deed_simulation"):
                deed_consequence = tracker.track_deed_consequence(prospection_output["deed_simulation"])
            sphere = prospection_output.get("sphere")
            rings = prospection_output.get("rings") or {}
            if sphere is not None:
                state["qbrain"]["sphere"] = {
                    "center": sphere.center.as_dict(),
                    "radius_m": sphere.radius,
                    "history": copy.deepcopy(sphere.history),
                }
            state["qbrain"]["rings"] = {
                "angles_at_current_t": rings.get("angles_at_current_t"),
                "ring_a_markers": len((rings.get("ring_a") or {}).get("markers") or []),
                "ring_b_markers": len((rings.get("ring_b") or {}).get("markers") or []),
            }
            perception = core_output.get("perception") or {}
            if perception.get("network") is not None:
                state["qbrain"]["neural_network"] = perception["network"].as_dict()
            state["qbrain"]["entropy"] = entropy_summary(state)
            state["qbrain"]["backend"] = {
                **(state["qbrain"].get("backend") or {}),
                "status": backend_status(),
                "last_search_scenarios": prospection_output.get("backend_search"),
            }
            state["qbrain"]["qpy_control"] = _qpy_summary(prospection_output.get("qpy_control"))
            state["qbrain"]["game_scale"] = game_scale()
            state["qbrain"]["dual_clock"] = dual_clock_context(state, contract=self.contract)
        elif record and not allow_action:
            blocked_reason = "; ".join(gate.get("reasons") or ["bramka samokrytyki zablokowała działanie"])
            state["qbrain"].setdefault("self_critical", {})["last_blocked_action"] = {
                "timestamp": _now_iso(),
                "generation": int(state.get("generation", 0)),
                "reason": blocked_reason,
                "gate": gate,
            }
        return {
            "status": "ok" if allow_action else "blocked_by_self_critical_gate",
            "input": {"action_gate": gate},
            "output": {
                "memory": memory,
                "consequence_decision": consequence,
                "entropy_decision_id": entropy_decision,
                "backend_decision_id": backend_decision,
                "deed_consequence_decision": deed_consequence,
                "blocked_reason": blocked_reason,
                "state_updated": bool(record and allow_action),
                "memory_updated": True,
                "counterfactual_scenarios_recorded_as_unobserved": memory.get("counterfactual_added"),
            },
            "memory": memory,
            "consequence": consequence,
            "entropy_decision_id": entropy_decision,
            "backend_decision_id": backend_decision,
            "deed_consequence": deed_consequence,
            "blocked_reason": blocked_reason,
        }

    # -- cykl poznawczy -----------------------------------------------------
    def cognitive_cycle(self, state, generations=5, record=False, current_date=None,
                        input_signals=None, extra_claims=None, execution_mode="atto"):
        """Pełny kanoniczny cykl Q-BRAIN v1.0 wykonywany zdarzeniami atto.

        Przy ``record=False`` cykl pracuje na kopii stanu; przy ``record=True``
        zapisuje pamięć, dziennik i — tylko gdy bramka samokrytyki pozwala —
        snapshot, decyzję projekcji oraz konsekwencje w księdze.
        """
        working = state if record else copy.deepcopy(state)
        ensure_qbrain_state(working, contract=self.contract)
        stage_outputs = {}
        canonical_flow = []

        def stage_handler(stage, event):
            if stage == "WEJŚCIE INFORMACYJNE":
                result = self.input_information(working, input_signals=input_signals)
            elif stage == "Q-BRAIN CORE":
                result = self.qbrain_core_stage(working, stage_outputs["WEJŚCIE INFORMACYJNE"])
            elif stage == "RETROSPEKCJA":
                result = self.retrospection_stage(working, stage_outputs["Q-BRAIN CORE"])
            elif stage == "PROSPEKCJA":
                result = self.prospection_stage(
                    working, stage_outputs["WEJŚCIE INFORMACYJNE"], stage_outputs["Q-BRAIN CORE"],
                    generations=generations, current_date=current_date, execution_mode=execution_mode)
            elif stage == "SELF-CRITICAL ENGINE":
                result = self.self_critical_stage(
                    working, stage_outputs["WEJŚCIE INFORMACYJNE"], stage_outputs["RETROSPEKCJA"],
                    stage_outputs["PROSPEKCJA"], record=record, extra_claims=extra_claims)
            elif stage == "WYNIK / DZIAŁANIE":
                result = self.result_action_stage(
                    working, stage_outputs["WEJŚCIE INFORMACYJNE"], stage_outputs["Q-BRAIN CORE"],
                    stage_outputs["RETROSPEKCJA"], stage_outputs["PROSPEKCJA"],
                    stage_outputs["SELF-CRITICAL ENGINE"], record=record)
            else:  # pragma: no cover - harmonogram zawiera tylko etapy kanoniczne
                result = {"status": "unknown_stage"}
            stage_outputs[stage] = result
            description = next((s["description_pl"] for s in CANONICAL_FLOW_STAGES if s["name"] == stage), "")
            canonical_flow.append({
                "stage": stage,
                "description_pl": description,
                "atto": event.atto,
                "macro_seconds": _round(event.atto / 30_000_000),
                "status": result.get("status", "ok"),
                "input": copy.deepcopy(result.get("input") or {}),
                "output_summary": _stage_output_summary(result),
            })
            return {"status": result.get("status", "ok")}

        atto_engine = AttoEngine(working)
        atto_result = atto_engine.run_qbrain_cycle(stage_handler)
        input_output = stage_outputs["WEJŚCIE INFORMACYJNE"]
        core_output = stage_outputs["Q-BRAIN CORE"]
        retrospection_output = stage_outputs["RETROSPEKCJA"]
        prospection_output = stage_outputs["PROSPEKCJA"]
        self_critical_output = stage_outputs["SELF-CRITICAL ENGINE"]
        result_output = stage_outputs["WYNIK / DZIAŁANIE"]
        projection = prospection_output.get("projection") or {}
        forecast_result = prospection_output.get("forecast") or {}
        retrospection = retrospection_output.get("retrospection") or {}
        metacognition = self_critical_output.get("metacognition") or {}
        perception = core_output.get("perception") or {}
        sphere = prospection_output.get("sphere")
        rings = prospection_output.get("rings") or {}
        visualization = build_visualization(
            working, projection=projection, forecast=forecast_result, contract=self.contract,
            input_signals=input_output.get("signals"), metacognition=metacognition)
        report = {
            "ok": True,
            "model": MODEL_NAME,
            "release": MODEL_RELEASE,
            "implemented_variant": IMPLEMENTED_VARIANT,
            "recorded": bool(record),
            "generation": int(working.get("generation", 0)),
            "timestamp": _now_iso(),
            "canonical_flow": canonical_flow,
            "canonical_flow_names": list(QBRAIN_STAGE_ORDER),
            "atto": atto_result.get("atto_report"),
            "dual_clock": atto_result.get("dual_clock"),
            "input_signals": input_output.get("signals"),
            "perception": {
                "metrics": perception.get("metrics"),
                "network_summary": perception.get("network_summary"),
                "fingerprint": perception.get("fingerprint"),
            },
            "memory": result_output.get("memory"),
            "retrospection": {
                "comparison": retrospection.get("comparison"),
                "causal_hypotheses": retrospection.get("causal_hypotheses"),
                "past_projection_accuracy": past_projection_accuracy(working, contract=self.contract),
                "atto_replay": retrospection.get("atto_replay"),
            },
            "projection": projection_summary(projection),
            "scenario_probabilities": projection.get("scenario_probabilities"),
            "scenario_temperature": projection.get("scenario_temperature"),
            "entropy": projection.get("entropy"),
            "qpy_control": projection.get("qpy_control"),
            "backend": {
                "status": backend_status(),
                "comparison": prospection_output.get("backend_comparison"),
                "search_scenarios": prospection_output.get("backend_search"),
            },
            "forecast": {
                "recommended_variant": forecast_result.get("recommended_variant"),
                "highest_seismic_risk": forecast_result.get("highest_seismic_risk"),
                "dominant_weather": (forecast_result.get("weather") or {}).get("dominant_weather"),
                "species_migrations": forecast_result.get("species_migrations"),
            },
            "deed_simulation": prospection_output.get("deed_simulation"),
            "emergent_pressure": prospection_output.get("emergent_pressure"),
            "sphere": {
                "center": sphere.center.as_dict() if sphere is not None else None,
                "radius_m": sphere.radius if sphere is not None else None,
                "shells": sphere.shells() if sphere is not None else [],
                "integration": prospection_output.get("sphere_integration"),
            },
            "rings": {
                "perpendicular": rings.get("perpendicular"),
                "counter_rotating": rings.get("counter_rotating"),
                "angles_at_current_t": rings.get("angles_at_current_t"),
                "ring_a_markers": len((rings.get("ring_a") or {}).get("markers") or []),
                "ring_b_markers": len((rings.get("ring_b") or {}).get("markers") or []),
            },
            "metacognition": {
                "claims_generated": metacognition.get("claims_generated"),
                "verdict_counts": metacognition.get("verdict_counts"),
                "self_criticism_sentence": metacognition.get("self_criticism_sentence"),
                "epistemic_journal": metacognition.get("epistemic_journal"),
                "meta_assessment": metacognition.get("meta_assessment"),
                "action_gate": metacognition.get("action_gate"),
                "shared_epistemic_journal": metacognition.get("shared_epistemic_journal"),
            },
            "self_critical_engine": metacognition.get("self_critical_engine"),
            "action_gate": metacognition.get("action_gate"),
            "consequence_decision": result_output.get("consequence"),
            "entropy_decision_id": result_output.get("entropy_decision_id"),
            "backend_decision_id": result_output.get("backend_decision_id"),
            "blocked_reason": result_output.get("blocked_reason"),
            "visualization_summary": visualization_summary(visualization),
            "visualization": visualization,
            "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
            "self_critical_principle": SELF_CRITICAL_PRINCIPLE,
            "scientific_status": SCIENTIFIC_STATUS,
        }
        if record:
            working["qbrain"]["last_cognitive_cycle"] = {
                "timestamp": report["timestamp"],
                "generation": report["generation"],
                "canonical_flow": [item["stage"] for item in canonical_flow],
                "projection": report["projection"],
                "metacognition": report["metacognition"],
                "action_gate": report["action_gate"],
                "consequence_decision_id": (result_output.get("consequence") or {}).get("id"),
                "entropy_decision_id": report["entropy_decision_id"],
                "backend_decision_id": report["backend_decision_id"],
                "blocked_reason": report["blocked_reason"],
            }
        return report

    def admin_text(self, state):
        return admin_text(state, contract=self.contract)


def _stage_output_summary(result):
    output = result.get("output") or {}
    summary = {}
    for key in (
        "signal_count", "metrics", "projection", "scenario_temperature",
        "claims_generated", "verdict_counts", "action_gate", "state_updated",
        "memory_updated", "counterfactual_scenarios_recorded_as_unobserved",
        "blocked_reason",
    ):
        if key in output:
            summary[key] = copy.deepcopy(output[key])
    if "network_summary" in output:
        summary["network_summary"] = {
            "neuron_count": output["network_summary"].get("neuron_count"),
            "connection_count": output["network_summary"].get("connection_count"),
            "risk_activation": output["network_summary"].get("risk_activation"),
            "planck_grid": output["network_summary"].get("planck_grid"),
        }
    if "forecast" in output:
        summary["forecast"] = copy.deepcopy(output["forecast"])
    if "deed_simulation" in output and output["deed_simulation"]:
        deed = output["deed_simulation"]
        summary["deed_simulation"] = {
            "deed": deed.get("deed"), "morality_after": deed.get("morality_after"),
            "fate_path_after": deed.get("fate_path_after"),
            "recommendation": deed.get("recommendation"),
        }
    if "memory" in output:
        memory = output["memory"] or {}
        summary["memory"] = {
            "short_term": memory.get("short_term"),
            "long_term": memory.get("long_term"),
            "spatial": memory.get("spatial"),
            "episodic": memory.get("episodic"),
            "counterfactual": memory.get("counterfactual"),
        }
    return summary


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


def cognitive_cycle(state, generations=5, record=False, contract=None, current_date=None,
                    input_signals=None, extra_claims=None, execution_mode="atto"):
    return QBRAINCore(contract=contract).cognitive_cycle(
        state, generations=generations, record=record, current_date=current_date,
        input_signals=input_signals, extra_claims=extra_claims, execution_mode=execution_mode)


__all__ = [
    "QBRAINCore", "admin_text", "cognitive_cycle", "package_info", "PACKAGE_STRUCTURE",
    "CANONICAL_FLOW_STAGES", "QBRAIN_STAGE_ORDER",
]
