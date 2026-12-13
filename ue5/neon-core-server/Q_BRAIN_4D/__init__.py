#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Q-BRAIN 4D v1.0 — zintegrowana architektura obliczeniowa NEON-a.

Koncepcja Wiktora: centralna kula obliczeniowa (przestrzenna sieć neuronów
XYZ z aktywacją, pamięcią, połączeniami i historią zmian), dwa prostopadłe
pierścienie czasowe obracające się w przeciwnych kierunkach (A retrospektywny,
B prospektywny), reprezentacja Q = (x, y, z, t), pamięć z rozdzielonymi
statusami epistemicznymi (w tym pamięć kontrfaktyczna), metapoznanie
(generator, krytyk, weryfikator, rewizja, dziennik epistemiczny),
odpowiedzialność algorytmiczna, wizualizacja atomowa i benchmarki.

Zasada fundamentalna: geometria musi mieć funkcję, czas musi mieć formalną
definicję, a inteligencja musi być oceniana na podstawie mierzalnych
wyników. Status naukowy: autorska koncepcja eksperymentalna gry, nie
potwierdzona teoria fizyczna ani model ludzkiego mózgu.
"""

from .core import (
    FUNDAMENTAL_PRINCIPLE,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    MODEL_VERSION,
    PACKAGE_STRUCTURE,
    SCIENTIFIC_STATUS,
    VERSION_PLAN,
    Coordinate4D,
    QBRAINCore,
    TimeStepParameters,
    WorldState4D,
    admin_text,
    calculate_metrics,
    cognitive_cycle,
    coordinate_model,
    ensure_qbrain_state,
    package_info,
    projection_summary,
    record_analysis,
    record_deed_event,
    record_projection_decision,
    record_snapshot,
    snapshot_world,
    state_fingerprint,
)
from .experiments import run_benchmarks
from .geometry import (
    CognitiveSphere,
    TemporalRing,
    build_sphere,
    prospective_ring,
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
from .metacognition import EpistemicJournal, RevisionEngine, run_metacognition_cycle
from .neural_network import NeuralNetwork, Neuron, build_network, run_network
from .responsibility import ConsequenceTracker, consequence_report
from .time_engine import (
    forecast,
    project_emergent_pressure,
    project_variants,
    retrospection_report,
    simulate_deed,
    timeline_view,
)
from .visualization import build_visualization, visualization_summary

__version__ = MODEL_RELEASE

__all__ = [
    "__version__", "MODEL_NAME", "MODEL_VERSION", "MODEL_RELEASE",
    "MODEL_DEFINITION", "FUNDAMENTAL_PRINCIPLE", "SCIENTIFIC_STATUS",
    "VERSION_PLAN", "PACKAGE_STRUCTURE", "Coordinate4D", "TimeStepParameters",
    "QBRAINCore", "WorldState4D", "admin_text", "calculate_metrics",
    "cognitive_cycle", "coordinate_model", "ensure_qbrain_state",
    "package_info", "projection_summary", "record_analysis",
    "record_deed_event", "record_projection_decision", "record_snapshot",
    "snapshot_world", "state_fingerprint", "run_benchmarks",
    "CognitiveSphere", "TemporalRing", "build_sphere", "prospective_ring",
    "retrospective_ring", "rings_state", "spatial_graph",
    "CounterfactualMemory", "EpisodicMemory", "LongTermMemory",
    "ShortTermMemory", "SpatialMemory", "memory_summary", "EpistemicJournal",
    "RevisionEngine", "run_metacognition_cycle", "NeuralNetwork", "Neuron",
    "build_network", "run_network", "ConsequenceTracker",
    "consequence_report", "forecast", "project_emergent_pressure",
    "project_variants", "retrospection_report", "simulate_deed",
    "timeline_view", "build_visualization", "visualization_summary",
]
