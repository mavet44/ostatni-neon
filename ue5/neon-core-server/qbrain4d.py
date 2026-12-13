#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Q-BRAIN 4D — fasada zgodności pakietu Q_BRAIN_4D v1.0.

Definicja Wiktora:
    „Q-BRAIN 4D — koncepcja przestrzennego modelu obliczeniowego 3D/4D.
    Czas jest w nim zmienną obliczeniową, a nie dowodem na fizyczne
    istnienie dodatkowego wymiaru przestrzennego.”

Implementacja została przebudowana do pakietu ``Q_BRAIN_4D/`` według
struktury Wiktora (core, geometry, neural_network, time_engine, memory,
metacognition, responsibility, visualization, experiments). Ten moduł
zachowuje dotychczasowe API używane przez serwer NEON-a i SCI, aby
endpointy /qbrain/* działały bez zmian. Nowe możliwości v1.0 (kula
obliczeniowa, pierścienie A/B, pamięć kontrfaktyczna, dziennik epistemiczny,
kanoniczny przepływ, samokrytyka, entropia, backendy C/Q/H, wirtualna skala
Plancka, skala gry, atto-czas, QPY jako język sterowania, wizualizacja
Wiktora i benchmarki) są dostępne przez ``Q_BRAIN_4D`` oraz reeksportowane
poniżej. Bieżąca implementacja to Q-BRAIN C.

Zasada fundamentalna: geometria musi mieć funkcję, czas musi mieć formalną
definicję, a inteligencja musi być oceniana na podstawie mierzalnych
wyników. Status naukowy: autorska koncepcja eksperymentalna gry, nie
potwierdzona teoria fizyczna ani model ludzkiego mózgu.
"""

from __future__ import annotations

import sys
from pathlib import Path

try:
    import Q_BRAIN_4D as _pkg
except ImportError:  # pragma: no cover - import spoza katalogu serwera
    _here = str(Path(__file__).resolve().parent)
    if _here not in sys.path:
        sys.path.insert(0, _here)
    import Q_BRAIN_4D as _pkg

from Q_BRAIN_4D.core.brain_core import CANONICAL_FLOW_STAGES, QBRAINCore, admin_text, cognitive_cycle, package_info
from Q_BRAIN_4D.core.entropy import (
    entropy_prediction_context,
    entropy_signal_for_emergent,
    entropy_summary,
    measure_and_control_entropy,
    measure_entropy,
)
from Q_BRAIN_4D.core.quantum_interface import (
    ClassicalBackend,
    ClassicalFallback,
    HybridBackend,
    QuantumBackend,
    QuantumBackendStub,
    QuantumHardwareUnavailable,
    backend_status,
    benchmark_backends,
    compare_backend_results,
    detect_classical_environment,
)
from Q_BRAIN_4D.core.coordinate_system import (
    ANALYSIS_LOG_MAX_ENTRIES,
    DECISION_LOG_MAX_ENTRIES,
    DEFAULT_CONTRACT,
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_JOURNAL_MAX_ENTRIES,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    EPISTEMIC_SIMULATION,
    EPISTEMIC_STATUSES,
    FUNDAMENTAL_PRINCIPLE,
    IMPLEMENTED_VARIANT,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    MODEL_VERSION,
    PACKAGE_VERSION,
    REGION_FIELDS,
    SCIENTIFIC_STATUS,
    TIMELINE_MAX_ENTRIES,
    VARIANT_C,
    VARIANT_H,
    VARIANT_PLAN,
    VARIANT_Q,
    VERSION_PLAN,
    Coordinate4D,
    TimeStepParameters,
    VirtualPlanckScale,
    coordinate_model,
    convert_length,
    game_scale,
    game_time_to_t,
    generation_to_atto,
    meters_to_vp,
    planck_grid_index,
    quantize_coordinate4d,
    spatial_distance_planck,
    trajectory_4d,
    virtual_planck_scale,
    vp_to_meters,
    _clamp,
    _contract,
    _date_value,
    _now_iso,
    _region_display,
    _round,
    _seismic_max,
    _seismic_regions,
    _timestamp_date,
)
from Q_BRAIN_4D.core.state_engine import (
    WorldState4D,
    calculate_metrics,
    ensure_qbrain_state,
    projection_summary,
    record_analysis,
    record_deed_event,
    record_projection_decision,
    record_snapshot,
    snapshot_world,
    state_fingerprint,
    _historical_timeline_entries,
    _snapshot_signature,
    _sort_timeline,
)
from Q_BRAIN_4D.experiments.benchmarks import run_benchmarks
from Q_BRAIN_4D.geometry.qpy_control import (
    OBJECT_CLASSES,
    QPY_OBJECT_TABLE,
    QPY_OBJECT_TYPES,
    QPY_STAGE_ORDER,
    Field,
    Gate,
    Link,
    Node,
    QPYObject,
    QPYProgram,
    Ring,
    Sphere,
    TimeNode,
    Vector,
    build_qpy_control_program,
    program_from_qpy_state,
    qpy_control_context,
    qpy_control_summary,
)
from Q_BRAIN_4D.geometry.rings import TemporalRing, prospective_ring, retrospective_ring, rings_state
from Q_BRAIN_4D.geometry.sphere import CognitiveSphere, build_sphere
from Q_BRAIN_4D.geometry.spatial_nodes import planck_grid_edges, planck_grid_nodes, planck_neuron_grid, spatial_graph
from Q_BRAIN_4D.memory import (
    CounterfactualMemory,
    EpisodicMemory,
    LongTermMemory,
    ShortTermMemory,
    SpatialMemory,
    memory_summary,
)
from Q_BRAIN_4D.metacognition.critic import CycleCritic
from Q_BRAIN_4D.metacognition.revision import (
    SELF_CRITICAL_PRINCIPLE,
    EpistemicJournal,
    RevisionEngine,
    SelfCriticalEngine,
    run_metacognition_cycle,
)
from Q_BRAIN_4D.neural_network.connections import NeuralNetwork, build_network, run_network
from Q_BRAIN_4D.neural_network.neurons import build_planck_grid_neurons
from Q_BRAIN_4D.responsibility.consequence_tracker import ConsequenceTracker, consequence_report
from Q_BRAIN_4D.time_engine.prediction import (
    EVENT_POOL,
    MONTH_BASE_TEMPERATURE,
    NEW_SPECIES_POOL,
    REGION_TEMPERATURE_CORRECTION,
    TRAIT_POOL,
    forecast,
    project_emergent_pressure,
    project_variants,
    simulate_deed,
    species_region_affinity,
    _aggression_multiplier,
    _apply_deed_region_effect,
    _apply_projected_earthquake,
    _fate_path,
    _fate_quest,
    _market_multiplier,
    _migration_forecast,
    _project_event,
    _risk_level,
    _seismic_probability,
    _shift_seismic_activity,
    _simulate_step,
    _simulate_variant,
    _species_region_affinity,
    _temperature_estimate,
    _variant_risks,
    _weather_probabilities,
)
from Q_BRAIN_4D.time_engine.retrospection import (
    historical_region_slopes,
    past_projection_accuracy,
    retrospection_report,
    _historical_region_slopes,
    _linear_slope,
)
from Q_BRAIN_4D.time_engine.atto_engine import AttoEngine, compare_universe_day_modes, run_universe_day
from Q_BRAIN_4D.time_engine.temporal_state import DualClock, EventQueue, dual_clock_context, replay_history_atto, time_context, timeline_view
from Q_BRAIN_4D.visualization.spatial_interface import PALETTE, VISUAL_REFERENCE, build_visualization, render_svg, visualization_summary

Q_BRAIN_4D = _pkg
PACKAGE = _pkg

__all__ = [
    "Q_BRAIN_4D", "PACKAGE", "MODEL_NAME", "MODEL_VERSION", "MODEL_RELEASE",
    "PACKAGE_VERSION", "MODEL_DEFINITION", "FUNDAMENTAL_PRINCIPLE",
    "SCIENTIFIC_STATUS", "VERSION_PLAN", "DEFAULT_CONTRACT", "EVENT_POOL",
    "TRAIT_POOL", "NEW_SPECIES_POOL", "REGION_FIELDS",
    "MONTH_BASE_TEMPERATURE", "REGION_TEMPERATURE_CORRECTION",
    "TIMELINE_MAX_ENTRIES", "DECISION_LOG_MAX_ENTRIES",
    "ANALYSIS_LOG_MAX_ENTRIES", "EPISTEMIC_JOURNAL_MAX_ENTRIES",
    "EPISTEMIC_OBSERVED_FACT", "EPISTEMIC_PREDICTION", "EPISTEMIC_HYPOTHESIS",
    "EPISTEMIC_SIMULATION", "EPISTEMIC_COUNTERFACTUAL", "EPISTEMIC_STATUSES",
    "Coordinate4D", "TimeStepParameters", "coordinate_model",
    "calculate_metrics", "snapshot_world", "ensure_qbrain_state",
    "record_snapshot", "record_deed_event", "timeline_view", "time_context",
    "project_variants", "projection_summary", "record_projection_decision",
    "record_analysis", "forecast", "simulate_deed", "admin_text",
    "species_region_affinity", "project_emergent_pressure",
    "retrospection_report", "historical_region_slopes",
    "past_projection_accuracy", "state_fingerprint", "WorldState4D",
    "QBRAINCore", "cognitive_cycle", "package_info", "CognitiveSphere",
    "build_sphere", "TemporalRing", "retrospective_ring", "prospective_ring",
    "rings_state", "spatial_graph", "NeuralNetwork", "build_network",
    "run_network", "ShortTermMemory", "LongTermMemory", "SpatialMemory",
    "EpisodicMemory", "CounterfactualMemory", "memory_summary",
    "EpistemicJournal", "RevisionEngine", "run_metacognition_cycle",
    "ConsequenceTracker", "consequence_report", "build_visualization",
    "visualization_summary", "run_benchmarks",
    "CANONICAL_FLOW_STAGES", "SELF_CRITICAL_PRINCIPLE", "VARIANT_PLAN", "VARIANT_C",
    "VARIANT_Q", "VARIANT_H", "IMPLEMENTED_VARIANT", "VirtualPlanckScale", "game_scale",
    "virtual_planck_scale", "convert_length", "meters_to_vp", "vp_to_meters", "game_time_to_t",
    "generation_to_atto", "planck_grid_index", "quantize_coordinate4d", "spatial_distance_planck",
    "trajectory_4d", "measure_entropy", "entropy_prediction_context", "entropy_signal_for_emergent",
    "measure_and_control_entropy", "entropy_summary", "QuantumBackend", "ClassicalBackend",
    "ClassicalFallback", "QuantumBackendStub", "HybridBackend", "QuantumHardwareUnavailable",
    "backend_status", "benchmark_backends", "compare_backend_results", "detect_classical_environment",
    "planck_grid_nodes", "planck_grid_edges", "planck_neuron_grid", "build_planck_grid_neurons",
    "QPY_OBJECT_TABLE", "QPY_OBJECT_TYPES", "QPY_STAGE_ORDER", "OBJECT_CLASSES", "QPYObject",
    "Sphere", "Node", "Link", "Ring", "Vector", "Gate", "Field", "TimeNode", "QPYProgram",
    "build_qpy_control_program", "program_from_qpy_state", "qpy_control_context", "qpy_control_summary",
    "CycleCritic", "SelfCriticalEngine", "DualClock", "EventQueue", "dual_clock_context",
    "replay_history_atto", "AttoEngine", "run_universe_day", "compare_universe_day_modes",
    "render_svg", "PALETTE", "VISUAL_REFERENCE",
]
