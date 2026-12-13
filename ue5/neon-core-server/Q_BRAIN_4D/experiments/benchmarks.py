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
- porównanie warstw wersji v0.1..v1.0 (koszt i poprawność każdej warstwy),
- kanoniczny przepływ i bramkę samokrytyki (fałszywa hipoteza, zapis decyzji),
- backendy C/Q/H (przewaga kwantowa tylko po benchmarku; bez sprzętu brak),
- entropię (pomiar, sterownik niski/wysoki, wpływ na predykcję i emergencję),
- wirtualną skalę Plancka i skalę gry (konwersje, koszt siatki i błąd pola),
- atto-czas (predykcja i dzień universum: wynik identyczny, mniej kroków),
- QPY jako język sterowania (parametr Gate zmienia predykcję, konflikty),
- wizualizację zgodną z obrazem Wiktora (kula, pierścienie, strumienie, SVG).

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
    IMPLEMENTED_VARIANT,
    MODEL_RELEASE,
    NEURAL_LOD_LEVELS,
    SCIENTIFIC_STATUS,
    VARIANT_PLAN,
    VERSION_PLAN,
    Coordinate4D,
    convert_length,
    field_at_position,
    game_scale,
    game_time_to_t,
    generation_to_atto,
    merge_contract as _contract,
    meters_to_vp,
    planck_grid_index,
    quantize_coordinate4d,
    region_position,
    round_value as _round,
    t_to_game_time,
    virtual_planck_scale,
    vp_to_meters,
)
from ..core.entropy import entropy_controller, measure_entropy
from ..core.quantum_interface import backend_status, benchmark_backends
from ..core.state_engine import calculate_metrics, ensure_qbrain_state, record_snapshot, snapshot_world
from ..geometry.rings import rings_state
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.long_term import LongTermMemory
from ..memory.short_term import ShortTermMemory
from ..memory.spatial_memory import SpatialMemory
from ..neural_network.connections import run_network
from ..geometry.qpy_control import QPY_OBJECT_TABLE, qpy_control_context
from ..geometry.spatial_nodes import planck_grid_edges, planck_grid_nodes, planck_neuron_grid
from ..time_engine.atto_engine import QBRAIN_STAGE_ORDER, compare_universe_day_modes
from ..time_engine.prediction import forecast, project_emergent_pressure, project_variants, simulate_deed, species_region_affinity
from ..time_engine.retrospection import retrospection_report
from ..time_engine.temporal_state import complete_snapshots, timeline_view
from ..visualization.spatial_interface import PALETTE, build_visualization, visualization_summary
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
    stream_count = int(viz_summary.get("input_streams", 0) or 0) + int(viz_summary.get("output_streams", 0) or 0)
    palette_ok = all((viz_summary.get("palette") or {}).get(key) == PALETTE.get(key) for key in ("neon_blue", "gold", "background_dark"))
    check("visualization_wiktor_style",
          palette_ok and viz_summary.get("svg_preview") is True
          and viz_summary.get("render_neurons", 0) > 0 and stream_count > 0
          and "#39c2ff" in visualization.get("svg_preview", "") and "Gate" in visualization.get("svg_preview", ""),
          f"paleta neonowy błękit+złoto, neuronów renderu: {viz_summary.get('render_neurons')}, strumieni: {stream_count}, SVG: {viz_summary.get('svg_preview')}")
    check("implemented_variant_c",
          IMPLEMENTED_VARIANT == "Q-BRAIN C" and working.get("qbrain", {}).get("variant", {}).get("implemented") == "Q-BRAIN C",
          "bieżąca implementacja oznaczona jako Q-BRAIN C")
    check("game_scale_conversions",
          meters_to_vp(1.0) == 1000.0 and vp_to_meters(1000.0) == 1.0
          and convert_length(1.0, "m", "cell") == 1.0
          and game_scale()["spatial_levels"][0]["name_pl"].startswith("wirtualna jednostka Plancka"),
          f"1 m = {meters_to_vp(1.0):.0f} vP; poziomy skali: {len(game_scale()['spatial_levels'])}")
    t_value = game_time_to_t(2, 3600.0)
    t_roundtrip = t_to_game_time(t_value["t_fraction"])
    check("time_t_roundtrip",
          t_roundtrip["t_generation"] == 2 and abs(t_roundtrip["seconds_of_day"] - 3600.0) < 1.0
          and generation_to_atto(1) == 2592000000000,
          f"Q=(x,y,z,t) roundtrip: gen {t_roundtrip['t_generation']}, {t_roundtrip['seconds_of_day']:.0f} s dnia")
    sample_coordinate = Coordinate4D(x=1.2344, y=2.0, z=0.0, t_generation=4)
    quantized = quantize_coordinate4d(sample_coordinate, lod="microcell")
    grid_index = planck_grid_index(sample_coordinate, lod="microcell")
    check("planck_quantization",
          abs(quantized.x - 1.0) < 1e-9 and grid_index["ix"] == 1 and grid_index["cell_planck_lengths"] == 1000
          and virtual_planck_scale()["virtual_planck_length_m"] == 0.001,
          f"kwantowanie do siatki vP: x={quantized.x}, indeks={grid_index['ix']}, komórka={grid_index['cell_planck_lengths']} vP")
    entropy_measurement = measure_entropy(working, projection=projection, forecast=fc)
    entropy_decision = entropy_controller(entropy_measurement, budget=0.5)
    check("entropy_measurement_range",
          0.0 <= entropy_measurement["observed_entropy"] <= 1.0
          and 0.0 <= entropy_measurement["effective_entropy"] <= 1.0
          and entropy_decision["mode"] in ("increase_artificial_entropy", "stabilize_entropy", "maintain_balance"),
          f"entropia efektywna: {entropy_measurement['effective_entropy']}, tryb: {entropy_decision['mode']}")
    check("atto_projection_stats",
          projection.get("atto_execution", {}).get("executed_steps", 0) > 0
          and projection.get("atto_execution", {}).get("skipped_steps", 0) > 0,
          f"atto: wykonanych {projection.get('atto_execution', {}).get('executed_steps')}, pominiętych pustych {projection.get('atto_execution', {}).get('skipped_steps')}")
    qpy_context = qpy_control_context(working, projection=projection, forecast=fc)
    check("qpy_control_program",
          len(QPY_OBJECT_TABLE) == 8 and qpy_context["control"]["action_gate"] in ("allow_action", "allow_with_caution", "block_action")
          and len(qpy_context["objects"]) >= 5,
          f"obiektów QPY: {len(qpy_context['objects'])}, bramka: {qpy_context['control']['action_gate']}")
    backend = backend_status()
    check("backend_status_honest",
          backend["implemented_variant"] == "Q-BRAIN C"
          and backend["quantum_q"]["available"] is False
          and "tylko" in backend["hybrid_h"]["delegation_policy"],
          f"C dostępny, Q niedostępny bez sprzętu, H: {backend['hybrid_h']['delegation_policy'][:48]}...")
    from ..core.brain_core import QBRAINCore

    cycle_state = copy.deepcopy(working)
    cycle_state.setdefault("emergent", {}).setdefault("active_chains", []).append({
        "chain_id": "EMG-BENCH", "rule": "storm_chain", "systems": ["weather", "emergent"],
        "scopes": ["Krakow"], "intensity": 0.55,
    })
    cycle = QBRAINCore(contract=contract).cognitive_cycle(
        cycle_state,
        input_signals={
            "deed": {"player": "Marcus", "deed": "KilledInnocent", "region": "Krakow", "morality": 0.0},
            "weather": {"dominant": "Burza neonowa", "region": "Krakow"},
            "emergent_event": {"chain_id": "EMG-BENCH", "region": "Krakow", "intensity": 0.55},
        })
    check("canonical_flow_stages",
          cycle.get("canonical_flow_names") == QBRAIN_STAGE_ORDER
          and cycle.get("action_gate", {}).get("gate") in ("allow_action", "allow_with_caution", "block_action"),
          f"etapy: {' → '.join(cycle.get('canonical_flow_names') or [])}")
    check("canonical_flow_counterfactual",
          cycle.get("memory", {}).get("counterfactual", {}).get("count", 0) >= 2
          and cycle.get("deed_simulation", {}).get("morality_after") == -25.0,
          f"kontrfaktyków: {cycle.get('memory', {}).get('counterfactual', {}).get('count')}, czyn: {cycle.get('deed_simulation', {}).get('morality_after')}")
    meta_assessment = cycle.get("metacognition", {}).get("meta_assessment", {})
    check("self_critical_meta_gate",
          meta_assessment.get("quality_score") is not None
          and cycle.get("metacognition", {}).get("claims_generated", 0) > 0,
          f"meta-jakość: {meta_assessment.get('quality_score')}, twierdzeń: {cycle.get('metacognition', {}).get('claims_generated')}")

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


def backend_benchmarks(repetitions=3):
    """C/Q/H: linia bazowa C, kandydat Q i decyzja H per operacja."""
    report = benchmark_backends(repetitions=repetitions)
    operations = report.get("operations", {})
    checks = []
    for operation, data in operations.items():
        classical = data.get("classical_baseline_c") or data.get("classical_c") or {}
        quantum = data.get("quantum_candidate_q") or data.get("quantum_candidate") or {}
        hybrid = data.get("hybrid_h") or data.get("hybrid") or {}
        advantage = data.get("advantage") or {}
        checks.append({
            "operation": operation,
            "classical_status": classical.get("status"),
            "quantum_status": quantum.get("status"),
            "quantum_advantage": bool(advantage.get("demonstrated") or advantage.get("advantage")),
            "hybrid_selected": hybrid.get("selected_variant"),
            "passed": (
                classical.get("status") == "ok"
                and quantum.get("status") == "unavailable"
                and not bool(advantage.get("demonstrated") or advantage.get("advantage"))
                and hybrid.get("selected_variant") == "Q-BRAIN C"
            ),
        })
    return {
        "report": report,
        "checks": checks,
        "all_passed": bool(checks) and all(c["passed"] for c in checks),
        "note": "Bez sprzętu kwantowego przewaga Q jest jawnie niewykazana; C jest linią bazową dla przyszłego sprzętu.",
    }


def entropy_benchmarks(state, contract=None):
    """Entropia: pomiar, sterownik skrajny, predykcja on/off i różnorodność emergencji."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    projection = project_variants(working, generations=5, contract=contract)
    fc = forecast(working, horizon_generations=5, horizon_days=7, contract=contract)
    measurement = measure_entropy(working, projection=projection, forecast=fc)
    low = entropy_controller({**measurement, "effective_entropy": 0.05, "observed_entropy": 0.05}, budget=0.5)
    high = entropy_controller({**measurement, "effective_entropy": 0.95, "observed_entropy": 0.95}, budget=0.5)

    synthetic = copy.deepcopy(working)
    truth = project_variants(synthetic, generations=5, contract=contract, base_seed=987654321)
    truth_variant = next(v for v in truth["variants"] if v["index"] == truth["recommended_variant"]["index"])
    truth_metrics = truth_variant["points"][-1]["metrics"]
    on = project_variants(synthetic, generations=5, contract=contract, base_seed=123456789, entropy_modulation=True)
    off = project_variants(synthetic, generations=5, contract=contract, base_seed=123456789, entropy_modulation=False)
    on_variant = next(v for v in on["variants"] if v["index"] == on["recommended_variant"]["index"])
    off_variant = next(v for v in off["variants"] if v["index"] == off["recommended_variant"]["index"])
    mae_on = _mae(on_variant["points"][-1]["metrics"], truth_metrics)
    mae_off = _mae(off_variant["points"][-1]["metrics"], truth_metrics)

    emergent_state = copy.deepcopy(working)
    emergent_state.setdefault("emergent", {}).setdefault("active_chains", []).extend([
        {"chain_id": "EMG-BENCH-1", "rule": "storm_chain", "systems": ["weather", "seismic"], "scopes": ["Krakow"], "intensity": 0.62},
        {"chain_id": "EMG-BENCH-2", "rule": "rumor_wave", "systems": ["rumor", "economy"], "scopes": ["Warszawa"], "intensity": 0.41},
    ])
    pressure = project_emergent_pressure(emergent_state, projection=projection)
    distinct_systems = sorted({
        system
        for chain in emergent_state.get("emergent", {}).get("active_chains", [])
        for system in chain.get("systems", [])
    })
    return {
        "measurement": measurement,
        "controller_current": entropy_controller(measurement, budget=0.5),
        "controller_low": low,
        "controller_high": high,
        "controller_passed": (
            low.get("mode") == "increase_artificial_entropy" and low.get("scenario_temperature", 1.0) > 1.0
            and high.get("mode") in ("stabilize_entropy", "decrease_entropy_stabilize") and high.get("scenario_temperature", 1.0) < 1.0
        ),
        "prediction_mae_entropy_on": mae_on,
        "prediction_mae_entropy_off": mae_off,
        "emergent_diversity": {
            "chains_projected": len(pressure.get("projected_chains", [])),
            "distinct_systems": distinct_systems,
            "entropy_mode": ((pressure.get("entropy") or {}).get("decision") or {}).get("mode"),
        },
        "all_passed": (
            0.0 <= measurement["effective_entropy"] <= 1.0
            and low.get("mode") == "increase_artificial_entropy"
            and high.get("mode") in ("stabilize_entropy", "decrease_entropy_stabilize")
            and mae_on is not None and mae_off is not None
            and len(pressure.get("projected_chains", [])) == 2
        ),
        "note": "Entropia jest modelem obliczeniowym gry inspirowanym naturą/kosmosem, nie fizyką termodynamiczną świata.",
    }


def planck_scale_benchmarks(state, contract=None):
    """Skala Plancka/skala gry: konwersje, koszt siatki i błąd pola przy LOD."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    conversions = {
        "meters_to_vp_1m": meters_to_vp(1.0),
        "vp_to_meters_1000vp": vp_to_meters(1000.0),
        "convert_1500m_to_cells": convert_length(1500.0, "m", "cell"),
        "convert_2000m_to_islands": convert_length(2000.0, "m", "island"),
        "game_scale": game_scale(),
    }
    sources = []
    generation = int(working.get("generation", 0))
    for region in working.get("regions", []):
        sources.append({
            "id": f"region:{region.get('region')}",
            "position": region_position(region.get("region"), working, generation, working.get("updated_at")),
            "strength": 0.2 + int(region.get("danger", 0)) * 0.05 + int(region.get("seismic_activity", 0)) * 0.04,
            "radius_m": 1500.0,
        })
    densities = {}
    for density in ("sparse", "adaptive", "dense", "planck"):
        result, timing = _time_call(lambda d=density: planck_neuron_grid(copy.deepcopy(working), density=d), repetitions=2)
        errors = []
        for node in result.get("nodes", [])[:24]:
            pos = node.get("position") or {}
            coordinate = Coordinate4D(
                x=float(pos.get("x", 0.0)), y=float(pos.get("y", 0.0)), z=float(pos.get("z", 0.0)),
                t_generation=generation, region=node.get("region"))
            exact = field_at_position(coordinate, sources, falloff="linear", lod="microcell")["field_value"]
            quantized = field_at_position(
                quantize_coordinate4d(coordinate, lod=(node.get("parameters") or {}).get("lod", "chunk")),
                sources, falloff="linear", lod=(node.get("parameters") or {}).get("lod", "chunk"))["field_value"]
            errors.append(abs(float(exact) - float(quantized)))
        densities[density] = {
            "node_count": result.get("node_count"),
            "edge_count": result.get("edge_count"),
            "lod_counts": result.get("lod_counts"),
            "estimated_operations": result.get("estimated_operations"),
            "timing": timing,
            "field_approximation_mae": _round(sum(errors) / len(errors)) if errors else None,
        }
    neural_lod = {}
    lod_density = {"local": "dense", "island": "adaptive", "world": "sparse"}
    for config in NEURAL_LOD_LEVELS:
        lod_name = config.get("lod")
        density = lod_density.get(lod_name, "adaptive")
        grid = planck_grid_nodes(copy.deepcopy(working), density=density, max_nodes=160)
        neural_lod[lod_name] = {
            "density": density,
            "cell_m": config.get("cell_m"),
            "node_count": grid.get("node_count"),
            "edge_count": len(planck_grid_edges(grid["nodes"])),
            "scope_pl": config.get("use") or config.get("name_pl"),
        }
    return {
        "conversions": conversions,
        "densities": densities,
        "neural_lod": neural_lod,
        "all_passed": (
            conversions["meters_to_vp_1m"] == 1000.0
            and all((densities[d]["node_count"] or 0) > 0 for d in densities)
            and all((densities[d]["field_approximation_mae"] is not None) for d in densities)
        ),
        "note": "Wirtualna skala Plancka jest dyskretyzacją obliczeniową gry (1 m = 1000 vP), nie symulacją fizyki 10^-35 m.",
    }


def atto_benchmarks(state, contract=None):
    """Atto: predykcja i dzień universum krok-po-kroku vs przeskakiwanie."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    atto_result, atto_timing = _time_call(
        lambda: project_variants(copy.deepcopy(working), generations=5, contract=contract, execution_mode="atto"), repetitions=3)
    step_result, step_timing = _time_call(
        lambda: project_variants(copy.deepcopy(working), generations=5, contract=contract, execution_mode="step_by_step"), repetitions=3)
    def numeric_payload(projection):
        return [
            {
                "index": variant.get("index"),
                "decision_score": variant.get("decision_score"),
                "max_risk": variant.get("max_risk"),
                "terminal_risk": variant.get("terminal_risk"),
                "points": [
                    {"generation": p.get("generation"), "metrics": p.get("metrics")}
                    for p in variant.get("points", [])
                ],
            }
            for variant in projection.get("variants", [])
        ]

    prediction_identical = numeric_payload(atto_result) == numeric_payload(step_result)
    universe = compare_universe_day_modes(copy.deepcopy(working), horizon_days=1)
    return {
        "prediction": {
            "identical_numeric_result": prediction_identical,
            "atto": {**atto_result.get("atto_execution", {}), "timing": atto_timing},
            "step_by_step": {**step_result.get("atto_execution", {}), "timing": step_timing},
        },
        "universe_day": universe,
        "all_passed": bool(prediction_identical and universe.get("identical_result")),
        "note": "Atto-czas jest parametrem symulacji kodu; wynik ma być identyczny, zmienia się tylko liczba wykonanych kroków.",
    }


def canonical_flow_benchmark(state, contract=None):
    """Pełny kanoniczny cykl na sygnałach: czyn + pogoda + zdarzenie emergentne."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    working.setdefault("emergent", {}).setdefault("active_chains", []).append({
        "chain_id": "EMG-BENCH-FLOW", "rule": "storm_chain", "systems": ["weather", "emergent"],
        "scopes": ["Krakow"], "intensity": 0.55,
    })
    from ..core.brain_core import QBRAINCore

    cycle, timing = _time_call(
        lambda: QBRAINCore(contract=contract).cognitive_cycle(
            copy.deepcopy(working),
            input_signals={
                "deed": {"player": "Marcus", "deed": "KilledInnocent", "region": "Krakow", "morality": 0.0},
                "weather": {"dominant": "Burza neonowa", "region": "Krakow"},
                "emergent_event": {"chain_id": "EMG-BENCH-FLOW", "region": "Krakow", "intensity": 0.55},
            }),
        repetitions=1)
    return {
        "stages": cycle.get("canonical_flow_names"),
        "stage_report": cycle.get("canonical_flow"),
        "action_gate": cycle.get("action_gate"),
        "atto": cycle.get("atto"),
        "deed_simulation": {
            "morality_after": (cycle.get("deed_simulation") or {}).get("morality_after"),
            "fate_path_after": (cycle.get("deed_simulation") or {}).get("fate_path_after"),
        },
        "memory_counterfactual_count": (cycle.get("memory") or {}).get("counterfactual", {}).get("count"),
        "timing": timing,
        "all_passed": (
            cycle.get("canonical_flow_names") == QBRAIN_STAGE_ORDER
            and (cycle.get("deed_simulation") or {}).get("morality_after") == -25.0
            and (cycle.get("memory") or {}).get("counterfactual", {}).get("count", 0) >= 2
        ),
    }


def self_critical_benchmark(state, contract=None):
    """Fałszywa hipoteza i zapis decyzji: przewidywany vs rzeczywisty skutek."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    projection = project_variants(working, generations=5, contract=contract)
    rings = rings_state(working, projection=projection, contract=contract)
    from ..metacognition.revision import run_metacognition_cycle
    from ..responsibility.consequence_tracker import ConsequenceTracker

    metacognition = run_metacognition_cycle(
        working,
        projection=projection,
        retrospection=retrospection_report(working, contract=contract),
        rings=rings,
        extra_claims=[{
            "kind": "region_safety",
            "text": "Kraków jest bezpieczny dla domów.",
            "subject": "Krakow",
            "region": "Krakow",
            "parameters": {"safe_for_houses": True},
            "confidence": 0.9,
        }],
        contract=contract)
    journal_entries = working.get("qbrain", {}).get("epistemic_journal", [])
    false_journal = next((e for e in journal_entries if "Kraków jest bezpieczny" in str(e.get("original_claim") or e.get("claim_text") or "")), {})
    false_revision = false_journal.get("revision") or {}
    if not false_revision:
        false_revisions = [
            revision for revision in metacognition.get("revisions", [])
            if "Kraków jest bezpieczny" in str(revision.get("original_claim") or revision.get("original_text") or "")
            or "Kraków jest bezpieczny" in str((revision.get("claim") or {}).get("text") or "")
        ]
        false_revision = false_revisions[0] if false_revisions else {}

    tracker = ConsequenceTracker(working, contract=contract)
    decision = tracker.track_qbrain_decision(
        "Benchmark samokrytyki: przewidywany skutek decyzji",
        decision_type="game_report",
        description="Decyzja benchmarkowa porównująca skutek przewidywany z rzeczywistym.",
        input_information={"benchmark": "self_critical", "region": "Krakow"},
        decision={"action": "observe", "reason": "fałszywa hipoteza odrzucona"},
        reasoning="Po odrzuceniu hipotezy system nie działa na jej podstawie.",
        confidence=0.8,
        predicted_effect={"risk": 0.2},
        expected_effects=[{"metric": "region_danger:Krakow", "expected_delta": 1.0, "tolerance": 0.5}],
        horizon_generations=0,
        sci_claims=[false_journal.get("sci_claim_id")] if false_journal.get("sci_claim_id") else [])
    decision_id = decision.get("decision_id") or decision.get("id")
    evaluation = tracker.evaluate_prediction_error(decision_id) if decision_id else {"ok": False}
    calibration = tracker.confidence_calibration()
    return {
        "false_hypothesis": {
            "verdict": false_revision.get("verdict") or false_journal.get("verdict"),
            "corrected_text": false_revision.get("corrected_text") or (false_journal.get("corrections") or {}).get("corrected_text"),
            "error_category": (false_revision.get("error_analysis") or false_journal.get("error_analysis") or {}).get("error_category")
            or (false_revision.get("error_analysis") or false_journal.get("error_analysis") or {}).get("category"),
            "ring_a_causes": (false_revision.get("ring_a_analysis") or false_journal.get("ring_a_analysis") or {}).get("causes"),
            "ring_b_consequences": (false_revision.get("ring_b_consequences") or false_journal.get("ring_b_consequences") or {}).get("consequences"),
            "journal_id": false_journal.get("entry_id") or false_journal.get("id"),
            "sci_claim_id": false_journal.get("sci_claim_id"),
        },
        "meta_assessment": metacognition.get("meta_assessment"),
        "action_gate": metacognition.get("action_gate"),
        "decision_record": {
            "decision_id": decision_id,
            "predicted_vs_actual": evaluation,
            "confidence_calibration": calibration,
        },
        "all_passed": (
            (false_revision.get("verdict") or false_journal.get("verdict")) == "refuted"
            and bool(false_journal)
            and bool(decision_id)
            and calibration.get("samples", 0) >= 1
        ),
    }


def qpy_benchmark(state, contract=None):
    """QPY steruje predykcją: zmiana Gate zmienia wynik; konflikt to samokrytyka."""
    contract = _contract(contract)
    working = copy.deepcopy(state)
    ensure_qbrain_state(working, contract=contract)
    baseline = project_variants(copy.deepcopy(working), generations=5, contract=contract)
    gated_state = copy.deepcopy(working)
    import qpy_spatial

    gate_position = region_position("Krakow", gated_state, int(gated_state.get("generation", 0)))
    gate_result = qpy_spatial.add_node(gated_state, {
        "actor": "Marcus",
        "program_id": "qbrain_control",
        "id": "bench_prediction_gate",
        "name": "Benchmark prediction gate",
        "object_type": "Gate",
        "domain": "qbrain",
        "region": "Krakow",
        "position": {"x": gate_position.x, "y": gate_position.y, "z": gate_position.z},
        "field_radius_m": 500.0,
        "field_shape": "sphere",
        "priority": 90,
        "parameters": {
            "qpy_control": True,
            "qpy_object_type": "Gate",
            "metric": "risk",
            "operator": "<=",
            "threshold": 0.01,
            "stage": "PROSPEKCJA",
        },
    })
    gated = project_variants(gated_state, generations=5, contract=contract)
    baseline_score = (baseline.get("recommended_variant") or {}).get("decision_score")
    gated_score = (gated.get("recommended_variant") or {}).get("decision_score")
    try:
        import qpy_spatial

        conflict_state = copy.deepcopy(working)
        conflict_result = qpy_spatial.add_node(conflict_state, {
            "actor": "Marcus",
            "program_id": "qbrain_control",
            "id": "bench_bad_field",
            "name": "Benchmark destructive field",
            "object_type": "Field",
            "domain": "seismic",
            "region": "BielskoBiala",
            "position": {"x": -2550.0, "y": 600.0, "z": 120.0},
            "field_radius_m": 500.0,
            "field_shape": "sphere",
            "parameters": {"effect": "seismic_destruction", "seismic_destruction": True, "destructive": True, "strength": 1.0},
        })
    except Exception as exc:  # pragma: no cover - raport benchmarkowy
        conflict_result = {"ok": False, "error": str(exc)}
    conflict_gate = ((conflict_result.get("self_critical") or {}).get("action_gate"))
    conflicts = conflict_result.get("conflicts") or []
    conflict_counts = conflict_result.get("conflict_counts") or {
        "errors": sum(1 for c in conflicts if c.get("severity") == "error"),
        "warnings": sum(1 for c in conflicts if c.get("severity") == "warning"),
        "total": len(conflicts),
    }
    def qpy_gate(projection):
        control = projection.get("qpy_control") or {}
        return control.get("action_gate") or (control.get("control") or {}).get("action_gate")

    return {
        "baseline_score": baseline_score,
        "gated_score": gated_score,
        "score_changed": baseline_score != gated_score,
        "gate_add_result": {
            "ok": gate_result.get("ok"),
            "responsibility_decision_id": gate_result.get("responsibility_decision_id"),
            "action_gate": ((gate_result.get("self_critical") or {}).get("action_gate")),
        },
        "baseline_qpy_gate": qpy_gate(baseline),
        "gated_qpy_gate": qpy_gate(gated),
        "gated_scenario_temperature": gated.get("scenario_temperature"),
        "conflict_self_critique": {
            "action_gate": conflict_gate,
            "conflict_counts": conflict_counts,
            "conflict_kinds": [c.get("kind") for c in conflicts],
            "responsibility_decision_id": conflict_result.get("responsibility_decision_id"),
        },
        "all_passed": baseline_score != gated_score and conflict_gate == "block_action" and conflict_counts.get("errors", 0) > 0,
    }


def run_benchmarks(state=None, state_path=None, contract=None, repetitions=3, save=True):
    """Pełny przebieg benchmarków Q-BRAIN 4D v1.0 z zapisem wyników."""
    contract = _contract(contract)
    base_state = _load_state(state=state, state_path=state_path)
    correctness = correctness_benchmarks(base_state, contract=contract)
    prediction = prediction_accuracy_benchmark(base_state, contract=contract)
    performance = performance_benchmarks(base_state, contract=contract, repetitions=repetitions)
    versions = version_comparison_benchmark(base_state, contract=contract)
    backends = backend_benchmarks(repetitions=repetitions)
    entropy = entropy_benchmarks(base_state, contract=contract)
    planck_scale = planck_scale_benchmarks(base_state, contract=contract)
    atto = atto_benchmarks(base_state, contract=contract)
    canonical_flow = canonical_flow_benchmark(base_state, contract=contract)
    self_critical = self_critical_benchmark(base_state, contract=contract)
    qpy = qpy_benchmark(base_state, contract=contract)
    results = {
        "model": "Q-BRAIN 4D",
        "release": MODEL_RELEASE,
        "implemented_variant": IMPLEMENTED_VARIANT,
        "variant_plan": VARIANT_PLAN,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "version_plan": VERSION_PLAN,
        "correctness": correctness,
        "prediction_accuracy": prediction,
        "performance": performance,
        "version_comparison": versions,
        "backends": backends,
        "entropy": entropy,
        "planck_scale": planck_scale,
        "atto": atto,
        "canonical_flow": canonical_flow,
        "self_critical": self_critical,
        "qpy": qpy,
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
    "performance_benchmarks", "version_comparison_benchmark", "backend_benchmarks",
    "entropy_benchmarks", "planck_scale_benchmarks", "atto_benchmarks",
    "canonical_flow_benchmark", "self_critical_benchmark", "qpy_benchmark",
    "run_benchmarks",
]
