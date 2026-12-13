#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Benchmarki Q-BRAIN 4D: trafność predykcji, poprawność i czas obliczeń.

Zasada fundamentalna koncepcji: inteligencja musi być oceniana na podstawie
mierzalnych wyników. Benchmarki mierzą więc:
- poprawność (kontrole kontraktów: oś czasu, projekcja, prognoza, symulacja
  czynu bez mutacji, geometria kuli i pierścieni, rozdzielenie epistemiczne),
- trafność predykcji (backtest na snapshotach historii oraz kontrolowany
  test syntetyczny: projekcja Q-BRAIN vs baseline „bez zmian”),
- czas obliczeń (projekcja, prognoza, cykl poznawczy, wizualizacja),
- porównanie warstw wersji v0.1..v1.0 (koszt i poprawność każdej warstwy).

Uczciwa granica: test syntetyczny używa tego samego symulatora jako źródła
prawdy, więc mierzy spójność implementacji i przewagę nad baseline, a nie
zewnętrzną trafność fizyczną. Backtest na prawdziwych snapshotach jest
raportowany osobno, gdy historia zawiera dość kompletnych snapshotów.
"""

from __future__ import annotations

import copy
import json
import os
import time

from ..core.coordinate_system import (
    FUNDAMENTAL_PRINCIPLE,
    MODEL_RELEASE,
    SCIENTIFIC_STATUS,
    VERSION_PLAN,
    merge_contract as _contract,
    round_value as _round,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state, record_snapshot, snapshot_world
from ..geometry.rings import rings_state
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.long_term import LongTermMemory
from ..memory.short_term import ShortTermMemory
from ..memory.spatial_memory import SpatialMemory
from ..neural_network.connections import run_network
from ..time_engine.prediction import forecast, project_variants, simulate_deed, species_region_affinity
from ..time_engine.retrospection import retrospection_report
from ..time_engine.temporal_state import complete_snapshots, timeline_view
from ..visualization.spatial_interface import build_visualization, visualization_summary
from .results import save_results, summarize_results

METRIC_KEYS = ("mean_fitness", "min_fitness", "avg_danger", "risk")


def _load_state(state=None, state_path=None):
    if state is not None:
        return copy.deepcopy(state)
    if state_path is None:
        state_path = os.path.join(
            os.path.dirname(os.path.abspath(__file__)), "..", "..", "world-state.json")
    with open(state_path, "r", encoding="utf-8") as handle:
        return json.load(handle)


def _time_call(fn, repetitions=3):
    times = []
    result = None
    for _ in range(max(1, int(repetitions))):
        start = time.perf_counter()
        result = fn()
        times.append((time.perf_counter() - start) * 1000.0)
    return result, {
        "mean_ms": _round(sum(times) / len(times), 3),
        "min_ms": _round(min(times), 3),
        "max_ms": _round(max(times), 3),
        "repetitions": len(times),
    }


def _mae(predicted, actual):
    errors = []
    for key in METRIC_KEYS:
        if key in predicted and key in actual:
            errors.append(abs(float(predicted[key]) - float(actual[key])))
    return _round(sum(errors) / len(errors)) if errors else None


def correctness_benchmarks(state, contract=None):
    """Kontrole poprawności kontraktów Q-BRAIN (każda mierzalna, zero deklaracji)."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    record_snapshot(working, "benchmark", contract=contract)
    checks = []

    def check(name, passed, detail):
        checks.append({"name": name, "passed": bool(passed), "detail": detail})

    timeline = timeline_view(working, limit=80, contract=contract)
    check("timeline_ok", timeline.get("ok") and timeline.get("timeline_count", 0) > 0,
          f"wpisów osi czasu: {timeline.get('timeline_count')}, snapshotów: {timeline.get('complete_snapshot_count')}")
    check("timeline_time_definition",
          "zmiennej obliczeniowej" in str(timeline.get("interpretation", "")),
          "oś czasu deklaruje t jako zmienną obliczeniową")

    before_species = copy.deepcopy(working.get("species", []))
    projection = project_variants(working, generations=5, contract=contract)
    check("projection_variants", len(projection.get("variants", [])) == 3,
          f"wariantów: {len(projection.get('variants', []))}")
    check("projection_no_mutation", working.get("species") == before_species and projection.get("world_mutated") is False,
          "projekcja nie mutuje stanu świata")
    probabilities = projection.get("scenario_probabilities", [])
    prob_sum = sum(float(p.get("probability", 0)) for p in probabilities)
    check("scenario_probabilities_sum", abs(prob_sum - 1.0) <= 0.01,
          f"suma prawdopodobieństw scenariuszy: {prob_sum:.3f}")
    recommended = projection.get("recommended_variant") or {}
    check("projection_recommendation",
          recommended.get("index") in (0, 1, 2) and bool(projection.get("decision_reason")),
          f"rekomendacja: {recommended.get('name')} ({recommended.get('decision_score')})")

    fc = forecast(working, horizon_generations=5, horizon_days=7, contract=contract)
    safe_probs = [
        r["seismic"]["probability_any_quake"] for r in fc.get("regions", [])
        if r.get("region") in set(contract["always_seismic_safe"])
    ]
    check("forecast_safe_regions", all(p == 0.0 for p in safe_probs),
          f"prawdopodobieństwa wstrząsu regionów bezpiecznych: {safe_probs}")
    check("forecast_regions", len(fc.get("regions", [])) == len(working.get("regions", [])),
          f"prognoz regionów: {len(fc.get('regions', []))}")
    check("forecast_migrations", len(fc.get("species_migrations", [])) == len(working.get("species", [])),
          f"prognoz migracji: {len(fc.get('species_migrations', []))}")

    deed_before = copy.deepcopy(working.get("players") or {})
    simulation = simulate_deed(working, "Marcus", "KilledInnocent", region="Krakow", contract=contract)
    check("simulate_deed_no_registration",
          simulation.get("deed_registered") is False and (working.get("players") or {}) == deed_before,
          "symulacja czynu nie rejestruje czynu i nie mutuje graczy")
    check("simulate_deed_fate", simulation.get("morality_after") == -25.0 and simulation.get("fate_path_after") == "Neutral",
          f"moralność po czynie: {simulation.get('morality_after')}, ścieżka: {simulation.get('fate_path_after')}")

    sphere, integration = build_sphere(
        working, forecast=fc, projection=projection,
        retrospection=retrospection_report(working, contract=contract),
        affinity_fn=species_region_affinity)
    check("sphere_neurons", len(sphere.network.neurons) >= 19,
          f"neuronów kuli: {len(sphere.network.neurons)}, połączeń: {len(sphere.network.connections)}")
    check("sphere_integration",
          integration.get("present") and integration.get("history") is not None and integration.get("scenarios") is not None,
          "kula integruje historię, teraźniejszość i scenariusze")

    rings = rings_state(working, projection=projection, forecast=fc, contract=contract, center=sphere.center)
    check("rings_perpendicular_counter_rotating",
          rings.get("perpendicular") and rings.get("counter_rotating"),
          f"płaszczyzny: {rings['ring_a']['plane']}/{rings['ring_b']['plane']}, kierunki: {rings['ring_a']['direction']}/{rings['ring_b']['direction']}")
    check("rings_markers",
          len(rings["ring_a"]["markers"]) > 0 and len(rings["ring_b"]["markers"]) > 0,
          f"markerów A: {len(rings['ring_a']['markers'])}, B: {len(rings['ring_b']['markers'])}")

    short_term = ShortTermMemory(working, contract=contract)
    short_term.observe(forecast=fc)
    long_term = LongTermMemory(working, contract=contract)
    long_term.learn_from_world()
    spatial = SpatialMemory(working, contract=contract)
    spatial.update_from_world(forecast=fc)
    episodic = EpisodicMemory(working, contract=contract)
    episodic.record_world_episodes()
    counterfactual = CounterfactualMemory(working, contract=contract)
    counterfactual.record_projection_counterfactuals(projection)
    check("memory_layers",
          short_term.summary()["count"] > 0 and long_term.summary()["count"] > 0
          and spatial.summary()["region_count"] == len(working.get("regions", [])),
          f"krótkoterminowa: {short_term.summary()['count']}, długoterminowa: {long_term.summary()['count']}, przestrzenna: {spatial.summary()['region_count']}")
    facts = long_term.facts_only()
    check("memory_epistemic_separation",
          all(r.get("epistemic_status") == "observed_fact" for r in facts.values())
          and all(e.get("epistemic_status") == "counterfactual" for e in counterfactual.counterfactuals()),
          "fakty oddzielone od kontrfaktyków we wszystkich warstwach pamięci")

    visualization = build_visualization(working, projection=projection, forecast=fc, contract=contract)
    viz_summary = visualization_summary(visualization)
    check("visualization_json",
          bool(json.dumps(visualization, ensure_ascii=False)) and viz_summary["spatial_nodes"] > 0,
          f"węzłów przestrzennych: {viz_summary['spatial_nodes']}, krawędzi: {viz_summary['spatial_edges']}, węzłów QPY: {viz_summary['qpy_nodes']}")

    passed = sum(1 for c in checks if c["passed"])
    return {
        "checks": checks,
        "passed": passed,
        "total": len(checks),
        "all_passed": passed == len(checks),
    }


def prediction_accuracy_benchmark(state, contract=None):
    """Trafność predykcji: backtest na snapshotach + test syntetyczny vs baseline."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    record_snapshot(working, "benchmark", contract=contract)
    snapshots = complete_snapshots(working, contract=contract)

    backtest = {"available": False, "pairs": 0, "qbrain_mae": None, "baseline_mae": None}
    if len(snapshots) >= 2:
        qbrain_errors = []
        baseline_errors = []
        pairs = 0
        for index in range(len(snapshots) - 1):
            before = snapshots[index]
            after = snapshots[index + 1]
            horizon = int(after["t"]["generation"]) - int(before["t"]["generation"])
            if horizon <= 0:
                continue
            past_state = copy.deepcopy(working)
            past_state["species"] = copy.deepcopy(before["space"]["species"])
            past_state["regions"] = copy.deepcopy(before["space"]["regions"])
            past_state["generation"] = int(before["t"]["generation"])
            projection = project_variants(past_state, generations=horizon, contract=contract)
            recommended = next(
                v for v in projection["variants"] if v["index"] == projection["recommended_variant"]["index"])
            predicted_metrics = recommended["points"][-1]["metrics"]
            actual_metrics = after["metrics"]
            qbrain_errors.append(_mae(predicted_metrics, actual_metrics))
            baseline_errors.append(_mae(before["metrics"], actual_metrics))
            pairs += 1
        qbrain_errors = [e for e in qbrain_errors if e is not None]
        baseline_errors = [e for e in baseline_errors if e is not None]
        if pairs and qbrain_errors:
            backtest = {
                "available": True,
                "pairs": pairs,
                "qbrain_mae": _round(sum(qbrain_errors) / len(qbrain_errors)),
                "baseline_mae": _round(sum(baseline_errors) / len(baseline_errors)) if baseline_errors else None,
                "basis": "kompletne snapshoty osi czasu: projekcja z t porównywana ze snapshotem t+h",
            }

    # Test syntetyczny: prawda z symulatora przy innym ziarnie niż projekcja.
    synthetic = copy.deepcopy(working)
    truth_projection = project_variants(
        synthetic, generations=5, contract=contract, base_seed=987654321)
    truth_variant = next(
        v for v in truth_projection["variants"]
        if v["index"] == truth_projection["recommended_variant"]["index"])
    truth_metrics = truth_variant["points"][-1]["metrics"]
    qbrain_projection = project_variants(
        synthetic, generations=5, contract=contract, base_seed=123456789)
    qbrain_variant = next(
        v for v in qbrain_projection["variants"]
        if v["index"] == qbrain_projection["recommended_variant"]["index"])
    qbrain_metrics = qbrain_variant["points"][-1]["metrics"]
    baseline_metrics = calculate_metrics(synthetic.get("species", []), synthetic.get("regions", []))
    synthetic_qbrain_mae = _mae(qbrain_metrics, truth_metrics)
    synthetic_baseline_mae = _mae(baseline_metrics, truth_metrics)

    qbrain_mae = backtest["qbrain_mae"] if backtest["available"] else synthetic_qbrain_mae
    baseline_mae = backtest["baseline_mae"] if backtest["available"] else synthetic_baseline_mae
    improvement = None
    if qbrain_mae is not None and baseline_mae:
        improvement = _round((baseline_mae - qbrain_mae) / baseline_mae)
    return {
        "backtest": backtest,
        "synthetic": {
            "qbrain_mae": synthetic_qbrain_mae,
            "baseline_mae": synthetic_baseline_mae,
            "basis": "prawda syntetyczna z symulatora (inne ziarno); mierzy spójność i przewagę nad baseline, nie trafność fizyczną",
        },
        "qbrain_mae": qbrain_mae,
        "baseline_mae": baseline_mae,
        "improvement_vs_baseline": improvement,
        "metrics_compared": list(METRIC_KEYS),
        "note": "MAE liczone na metrykach mean_fitness, min_fitness, avg_danger i risk.",
    }


def performance_benchmarks(state, contract=None, repetitions=3):
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    results = {}

    projection, timing = _time_call(
        lambda: project_variants(copy.deepcopy(working), generations=5, contract=contract), repetitions)
    results["project_variants_5gen"] = timing
    _, timing = _time_call(
        lambda: forecast(copy.deepcopy(working), horizon_generations=5, horizon_days=7, contract=contract), repetitions)
    results["forecast"] = timing
    _, timing = _time_call(
        lambda: simulate_deed(copy.deepcopy(working), "Marcus", "SavedLife", region="Krakow", contract=contract), repetitions)
    results["simulate_deed"] = timing
    _, timing = _time_call(
        lambda: timeline_view(copy.deepcopy(working), limit=80, contract=contract), repetitions)
    results["timeline_view"] = timing
    _, timing = _time_call(
        lambda: run_network(copy.deepcopy(working), affinity_fn=species_region_affinity), repetitions)
    results["neural_forward"] = timing
    fc = forecast(copy.deepcopy(working), horizon_generations=5, horizon_days=7, contract=contract)
    _, timing = _time_call(
        lambda: build_visualization(copy.deepcopy(working), projection=projection, forecast=fc, contract=contract), repetitions)
    results["visualization_build"] = timing
    return results


def version_comparison_benchmark(state, contract=None):
    """Porównanie warstw v0.1..v1.0: koszt czasowy i poprawność każdej warstwy."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    record_snapshot(working, "benchmark", contract=contract)
    versions = {}

    def layer(version, scope, fn, check_fn):
        result, timing = _time_call(fn, repetitions=2)
        versions[version] = {
            "scope": scope,
            "timing": timing,
            "passed": bool(check_fn(result)),
        }
        return result

    sphere_result = layer(
        "0.1", "kula obliczeniowa + neurony XYZ",
        lambda: build_sphere(copy.deepcopy(working), affinity_fn=species_region_affinity),
        lambda r: len(r[0].network.neurons) >= 19 and len(r[0].network.connections) > 0)
    spatial_result = layer(
        "0.2", "pamięć przestrzenna regionów i wysp",
        lambda: SpatialMemory(copy.deepcopy(working), contract=contract).memory_map(),
        lambda r: len(r.get("regions", {})) == len(working.get("regions", [])))
    projection = project_variants(copy.deepcopy(working), generations=5, contract=contract)
    rings_result = layer(
        "0.3", "pierścienie czasowe A i B",
        lambda: rings_state(copy.deepcopy(working), projection=projection, contract=contract),
        lambda r: r.get("perpendicular") and r.get("counter_rotating"))
    def _learning():
        network, activations, _signals = run_network(copy.deepcopy(working), affinity_fn=species_region_affinity)
        errors = {"system:risk": 0.2, "neon_core": 0.1}
        return network.learn_from_error(errors, generation=int(working.get("generation", 0)))

    learning_result = layer(
        "0.4", "dynamiczna sieć i uczenie wag",
        _learning,
        lambda r: r.get("ok") and r.get("changed_connections", 0) > 0)
    def _metacognition():
        from ..metacognition.revision import run_metacognition_cycle

        return run_metacognition_cycle(
            copy.deepcopy(working), projection=projection,
            retrospection=retrospection_report(copy.deepcopy(working), contract=contract),
            contract=contract)

    metacognition_result = layer(
        "0.5", "metapoznanie + dziennik epistemiczny",
        _metacognition,
        lambda r: r.get("ok") and r.get("claims_generated", 0) > 0 and r.get("epistemic_journal", {}).get("count", 0) > 0)
    def _full_cycle():
        from ..core.brain_core import QBRAINCore

        return QBRAINCore(contract=contract).cognitive_cycle(copy.deepcopy(working), generations=5)

    full_result = layer(
        "1.0", "zintegrowana architektura",
        _full_cycle,
        lambda r: r.get("ok") and r.get("sphere") and r.get("rings") and r.get("metacognition"))
    return versions


def run_benchmarks(state=None, state_path=None, contract=None, repetitions=3, save=True):
    """Pełny przebieg benchmarków Q-BRAIN 4D v1.0 z zapisem wyników."""
    contract = _contract(contract)
    base_state = _load_state(state=state, state_path=state_path)
    correctness = correctness_benchmarks(base_state, contract=contract)
    prediction = prediction_accuracy_benchmark(base_state, contract=contract)
    performance = performance_benchmarks(base_state, contract=contract, repetitions=repetitions)
    versions = version_comparison_benchmark(base_state, contract=contract)
    results = {
        "model": "Q-BRAIN 4D",
        "release": MODEL_RELEASE,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "version_plan": VERSION_PLAN,
        "correctness": correctness,
        "prediction_accuracy": prediction,
        "performance": performance,
        "version_comparison": versions,
        "honesty_note": (
            "Benchmarki mierzą poprawność implementacji, spójność predykcji "
            "względem baseline i czas obliczeń. Nie dowodzą fizycznego "
            "czwartego wymiaru ani modelu ludzkiego mózgu."
        ),
    }
    results["summary"] = summarize_results(results)
    saved = save_results(results) if save else {"ok": False, "note": "zapis pominięty"}
    results["saved"] = saved
    return results


if __name__ == "__main__":
    outcome = run_benchmarks()
    print(json.dumps(outcome["summary"], ensure_ascii=False, indent=2))
    print(f"Zapisano: {outcome['saved']}")


__all__ = [
    "correctness_benchmarks", "prediction_accuracy_benchmark",
    "performance_benchmarks", "version_comparison_benchmark", "run_benchmarks",
]
