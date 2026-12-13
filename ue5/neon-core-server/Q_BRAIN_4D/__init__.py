#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Q-BRAIN 4D v1.0 — zintegrowana architektura obliczeniowa NEON-a.

Bieżąca implementacja to Q-BRAIN C (CPU/GPU/RAM, klasyczne algorytmy),
punkt startowy projektu. Koncepcja Wiktora: centralna kula obliczeniowa,
dwa prostopadłe pierścienie czasowe obracające się w przeciwnych kierunkach
(A retrospektywny, B prospektywny), reprezentacja Q = (x, y, z, t), pamięć
z rozdzielonymi statusami epistemicznymi (w tym kontrfaktyczna), kanoniczny
przepływ WEJŚCIE → CORE → RETROSPEKCJA → PROSPEKCJA → SELF-CRITICAL ENGINE
→ WYNIK/DZIAŁANIE, entropia sterująca emergencją, wirtualna skala Plancka,
skala gry, dwa czasy (makro i atto), QPY SPATIAL jako język sterowania,
backendy C/Q/H, wizualizacja zgodna z obrazem Wiktora i benchmarki.

Zasada fundamentalna: geometria musi mieć funkcję, czas musi mieć formalną
definicję, a inteligencja musi być oceniana na podstawie mierzalnych
wyników. Q-BRAIN nie ufa samemu sobie. Status naukowy: autorska koncepcja
eksperymentalna gry, nie potwierdzona teoria fizyczna ani model mózgu.
"""

from .core import (
    CANONICAL_FLOW_STAGES,
    FUNDAMENTAL_PRINCIPLE,
    IMPLEMENTED_VARIANT,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    MODEL_VERSION,
    PACKAGE_STRUCTURE,
    SCIENTIFIC_STATUS,
    VARIANT_C,
    VARIANT_H,
    VARIANT_PLAN,
    VARIANT_Q,
    VERSION_PLAN,
    ClassicalBackend,
    ClassicalFallback,
    Coordinate4D,
    HybridBackend,
    QBRAINCore,
    QuantumBackend,
    QuantumBackendStub,
    QuantumHardwareUnavailable,
    TimeStepParameters,
    VirtualPlanckScale,
    WorldState4D,
    admin_text,
    backend_status,
    benchmark_backends,
    calculate_metrics,
    cognitive_cycle,
    coordinate_model,
    convert_length,
    ensure_qbrain_state,
    entropy_prediction_context,
    entropy_signal_for_emergent,
    entropy_summary,
    game_scale,
    game_time_to_t,
    generation_to_atto,
    measure_and_control_entropy,
    measure_entropy,
    meters_to_vp,
    package_info,
    planck_grid_index,
    projection_summary,
    quantize_coordinate4d,
    record_analysis,
    record_deed_event,
    record_projection_decision,
    record_snapshot,
    snapshot_world,
    spatial_distance_planck,
    state_fingerprint,
    trajectory_4d,
    virtual_planck_scale,
    vp_to_meters,
)
from .experiments import run_benchmarks
from .geometry import (
    OBJECT_CLASSES,
    QPY_OBJECT_TABLE,
    QPY_OBJECT_TYPES,
    QPY_STAGE_ORDER,
    CognitiveSphere,
    Field,
    Gate,
    Link,
    Node,
    QPYObject,
    QPYProgram,
    Ring,
    Sphere,
    TemporalRing,
    TimeNode,
    Vector,
    build_qpy_control_program,
    build_sphere,
    planck_grid_edges,
    planck_grid_nodes,
    planck_neuron_grid,
    program_from_qpy_state,
    prospective_ring,
    qpy_control_context,
    qpy_control_summary,
    retrospective_ring,
    rings_state,
    spatial_graph,
)
from .memory import (
    CounterfactualMemory,
    EpisodicMemory,
    LongTermMemory,
    ShortTermMemory,
    SpatialMemory,
    memory_summary,
)
from .metacognition import (
    SELF_CRITICAL_PRINCIPLE,
    CycleCritic,
    EpistemicJournal,
    RevisionEngine,
    SelfCriticalEngine,
    run_metacognition_cycle,
)
from .neural_network import NeuralNetwork, Neuron, build_network, build_planck_grid_neurons, run_network
from .responsibility import ConsequenceTracker, consequence_report
from .time_engine import (
    QBRAIN_STAGE_ORDER,
    AttoEngine,
    DualClock,
    EventQueue,
    compare_universe_day_modes,
    dual_clock_context,
    forecast,
    project_emergent_pressure,
    project_variants,
    replay_history_atto,
    retrospection_report,
    run_universe_day,
    simulate_deed,
    timeline_view,
)
from .visualization import PALETTE, VISUAL_REFERENCE, build_visualization, render_svg, visualization_summary

__version__ = MODEL_RELEASE

__all__ = [
    "__version__", "MODEL_NAME", "MODEL_VERSION", "MODEL_RELEASE",
    "MODEL_DEFINITION", "FUNDAMENTAL_PRINCIPLE", "SCIENTIFIC_STATUS",
    "VERSION_PLAN", "VARIANT_PLAN", "VARIANT_C", "VARIANT_Q", "VARIANT_H",
    "IMPLEMENTED_VARIANT", "PACKAGE_STRUCTURE", "CANONICAL_FLOW_STAGES", "QBRAIN_STAGE_ORDER",
    "Coordinate4D", "TimeStepParameters", "VirtualPlanckScale", "QBRAINCore", "WorldState4D",
    "admin_text", "calculate_metrics", "cognitive_cycle", "coordinate_model", "game_scale",
    "virtual_planck_scale", "convert_length", "meters_to_vp", "vp_to_meters", "game_time_to_t",
    "generation_to_atto", "planck_grid_index", "quantize_coordinate4d", "spatial_distance_planck",
    "trajectory_4d", "ensure_qbrain_state", "package_info", "projection_summary", "record_analysis",
    "record_deed_event", "record_projection_decision", "record_snapshot", "snapshot_world",
    "state_fingerprint", "run_benchmarks", "measure_entropy", "entropy_prediction_context",
    "entropy_signal_for_emergent", "measure_and_control_entropy", "entropy_summary",
    "QuantumBackend", "ClassicalBackend", "ClassicalFallback", "QuantumBackendStub",
    "HybridBackend", "QuantumHardwareUnavailable", "backend_status", "benchmark_backends",
    "CognitiveSphere", "TemporalRing", "build_sphere", "prospective_ring", "retrospective_ring",
    "rings_state", "spatial_graph", "planck_grid_nodes", "planck_grid_edges", "planck_neuron_grid",
    "QPY_OBJECT_TABLE", "QPY_OBJECT_TYPES", "QPY_STAGE_ORDER", "OBJECT_CLASSES", "QPYObject",
    "Sphere", "Node", "Link", "Ring", "Vector", "Gate", "Field", "TimeNode", "QPYProgram",
    "build_qpy_control_program", "program_from_qpy_state", "qpy_control_context", "qpy_control_summary",
    "CounterfactualMemory", "EpisodicMemory", "LongTermMemory", "ShortTermMemory", "SpatialMemory",
    "memory_summary", "EpistemicJournal", "RevisionEngine", "SelfCriticalEngine", "CycleCritic",
    "SELF_CRITICAL_PRINCIPLE", "run_metacognition_cycle", "NeuralNetwork", "Neuron", "build_network",
    "build_planck_grid_neurons", "run_network", "ConsequenceTracker", "consequence_report",
    "forecast", "project_emergent_pressure", "project_variants", "retrospection_report",
    "simulate_deed", "timeline_view", "DualClock", "EventQueue", "dual_clock_context",
    "replay_history_atto", "AttoEngine", "run_universe_day", "compare_universe_day_modes",
    "build_visualization", "visualization_summary", "render_svg", "PALETTE", "VISUAL_REFERENCE",
]
