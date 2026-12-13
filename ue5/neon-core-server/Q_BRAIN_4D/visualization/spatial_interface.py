#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Interfejs wizualizacji przestrzennej Q-BRAIN 4D (panel NEON-a).

Wizualizacja zamienia kulę obliczeniową, pierścienie czasowe, sieć neuronów
i graf QPY na dane JSON dla panelu NEON-a w grze i UE5: atomy (jądra węzłów),
orbity elektronów, wiązania molekularne, powłoki kuli oraz markery
Pierścienia A (fakty) i B (scenariusze). Kolory/stany epistemiczne są
rozdzielone w danych: fakty, predykcje, hipotezy i kontrfaktyki mają osobne
etykiety, aby panel nigdy nie pokazywał scenariusza jako faktu.
"""

from __future__ import annotations

import copy
import json

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    EPISTEMIC_SIMULATION,
    FUNDAMENTAL_PRINCIPLE,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    SCIENTIFIC_STATUS,
    merge_contract as _contract,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state
from ..geometry.rings import rings_for_region, rings_state
from ..geometry.spatial_nodes import spatial_graph
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.spatial_memory import SpatialMemory
from ..time_engine.prediction import species_region_affinity
from ..time_engine.retrospection import retrospection_report

EPISTEMIC_LEGEND = {
    EPISTEMIC_OBSERVED_FACT: {"label_pl": "fakt zaobserwowany", "style": "solid"},
    EPISTEMIC_PREDICTION: {"label_pl": "predykcja", "style": "dashed"},
    EPISTEMIC_HYPOTHESIS: {"label_pl": "hipoteza", "style": "dotted"},
    EPISTEMIC_SIMULATION: {"label_pl": "symulacja", "style": "dashed"},
    EPISTEMIC_COUNTERFACTUAL: {"label_pl": "scenariusz kontrfaktyczny", "style": "ghost"},
}


def build_visualization(state, projection=None, forecast=None, contract=None,
                        include_qpy=True, include_counterfactuals=True):
    """Buduje komplet danych wizualizacji atomowej Q-BRAIN 4D (JSON)."""
    contract = _contract(contract)
    ensure_qbrain_state(state, contract=contract)
    retrospection = retrospection_report(state, contract=contract)
    sphere, integration = build_sphere(
        state, forecast=forecast, projection=projection,
        retrospection=retrospection, affinity_fn=species_region_affinity)
    rings = rings_state(
        state, projection=projection, forecast=forecast,
        contract=contract, center=sphere.center)
    graph = spatial_graph(state, include_qpy=include_qpy, contract=contract)
    spatial_memory = SpatialMemory(state, contract=contract)
    memory_map = spatial_memory.memory_map()
    episodic = EpisodicMemory(state, contract=contract)
    counterfactual = CounterfactualMemory(state, contract=contract)
    metrics = calculate_metrics(state.get("species", []), state.get("regions", []))

    region_rings = {}
    for region in state.get("regions", []):
        region_rings[region.get("region")] = rings_for_region(state, region.get("region"), contract=contract)

    visualization = {
        "ok": True,
        "model": MODEL_NAME,
        "release": MODEL_RELEASE,
        "definition": MODEL_DEFINITION,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "generation": int(state.get("generation", 0)),
        "epistemic_legend": EPISTEMIC_LEGEND,
        "sphere": sphere.as_dict(),
        "integration": integration,
        "rings": {
            "ring_a": rings["ring_a"],
            "ring_b": rings["ring_b"],
            "perpendicular": rings["perpendicular"],
            "counter_rotating": rings["counter_rotating"],
            "angles_at_current_t": rings["angles_at_current_t"],
            "integration": rings["integration"],
        },
        "spatial_graph": graph,
        "region_rings": region_rings,
        "memory_map": memory_map,
        "episodic_memory": {
            "summary": episodic.summary(),
            "recent": episodic.episodes(limit=20),
        },
        "counterfactual_memory": {
            "summary": counterfactual.summary(),
            "episodes": counterfactual.counterfactuals(limit=20) if include_counterfactuals else [],
            "evaluation": counterfactual.evaluate_counterfactuals(),
        },
        "metrics": metrics,
        "panel_hints": {
            "atom_model": "węzeł = atom (jądro + orbity), pole = chmura elektronowa, krawędź = wiązanie molekularne (rząd 1/2/3)",
            "rings": "Pierścień A (XY, retrospektywny) i Pierścień B (XZ, prospektywny) obracają się w przeciwnych kierunkach; obrót jest reprezentacją obliczeniową",
            "epistemic_styles": "fakty rysowane linią ciągłą, predykcje przerywaną, hipotezy kropkowaną, kontrfaktyki jako duchy scenariuszy",
        },
    }
    return visualization


def visualization_summary(visualization):
    """Krótki opis wizualizacji dla raportów i benchmarków."""
    sphere = visualization.get("sphere") or {}
    graph = visualization.get("spatial_graph") or {}
    rings = visualization.get("rings") or {}
    return {
        "generation": visualization.get("generation"),
        "sphere_neurons": len(sphere.get("neurons") or []),
        "sphere_connections": len(sphere.get("connections") or []),
        "spatial_nodes": graph.get("node_count"),
        "spatial_edges": graph.get("edge_count"),
        "qpy_nodes": graph.get("qpy_node_count"),
        "ring_a_markers": len((rings.get("ring_a") or {}).get("markers") or []),
        "ring_b_markers": len((rings.get("ring_b") or {}).get("markers") or []),
        "counter_rotating": rings.get("counter_rotating"),
        "perpendicular": rings.get("perpendicular"),
    }


def export_json(state, path=None, projection=None, forecast=None, contract=None):
    """Eksportuje wizualizację do JSON; przy podanej ścieżce zapisuje plik."""
    visualization = build_visualization(
        state, projection=projection, forecast=forecast, contract=contract)
    text = json.dumps(visualization, ensure_ascii=False, indent=2)
    if path:
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
    return {"ok": True, "path": path, "bytes": len(text.encode("utf-8")), "summary": visualization_summary(visualization)}


__all__ = ["build_visualization", "visualization_summary", "export_json", "EPISTEMIC_LEGEND"]
