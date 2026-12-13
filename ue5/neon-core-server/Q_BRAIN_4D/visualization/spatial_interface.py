#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Interfejs wizualizacji przestrzennej Q-BRAIN 4D (panel NEON-a).

Wygląd jest dopasowany do wizualizacji Wiktora: świetlista kula-mózg
w centrum, dwa pierścienie wokół niej, strumienie danych wpływające
i wypływające, prostokątne bramy, ciemne tło obwodów, neonowy błękit
i złoto. Dane JSON opisują kulę (neurony jako świecące punkty i połączenia),
Pierścień A retrospektywny i Pierścień B prospektywny z kierunkami obrotu,
bramy QPY, strumienie wejścia/wyjścia, siatkę Plancka, obiekty QPY do
przesuwania dotykiem oraz paletę kolorów. Panel NEON-a w grze, wersja webowa
i Dom NEON-a w UE5 mają odwzorowywać ten wygląd: kula + dwa pierścienie +
strumienie + graf QPY.

Statusy epistemiczne pozostają rozdzielone: fakty rysowane są jako punkty
i linie ciągłe, predykcje jako scenariusze Pierścienia B, hipotezy jako
słabsze świecenie, a kontrfaktyki jako duchy scenariuszy.
"""

from __future__ import annotations

import copy
import json
import math

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    EPISTEMIC_SIMULATION,
    FUNDAMENTAL_PRINCIPLE,
    IMPLEMENTED_VARIANT,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    SCIENTIFIC_STATUS,
    game_scale,
    merge_contract as _contract,
    round_value as _round,
    virtual_planck_scale,
)
from ..core.entropy import entropy_summary
from ..core.quantum_interface import backend_status
from ..core.state_engine import calculate_metrics, ensure_qbrain_state
from ..geometry.qpy_control import QPY_OBJECT_TABLE, qpy_control_context
from ..geometry.rings import rings_for_region, rings_state
from ..geometry.spatial_nodes import spatial_graph
from ..geometry.sphere import build_sphere
from ..memory.episodic_memory import CounterfactualMemory, EpisodicMemory
from ..memory.spatial_memory import SpatialMemory
from ..time_engine.prediction import species_region_affinity
from ..time_engine.retrospection import retrospection_report
from ..time_engine.temporal_state import dual_clock_context

EPISTEMIC_LEGEND = {
    EPISTEMIC_OBSERVED_FACT: {"label_pl": "fakt zaobserwowany", "style": "solid"},
    EPISTEMIC_PREDICTION: {"label_pl": "predykcja", "style": "dashed"},
    EPISTEMIC_HYPOTHESIS: {"label_pl": "hipoteza", "style": "dotted"},
    EPISTEMIC_SIMULATION: {"label_pl": "symulacja", "style": "dashed"},
    EPISTEMIC_COUNTERFACTUAL: {"label_pl": "scenariusz kontrfaktyczny", "style": "ghost"},
}

VISUAL_REFERENCE = {
    "source": "wizualizacja Q-BRAIN 4D Wiktora (2026-12-13)",
    "description_pl": (
        "świetlista kula-mózg w centrum, dwa pierścienie wokół niej, "
        "strumienie danych wpływające i wypływające, prostokątne bramy, "
        "ciemne tło obwodów, neonowy błękit i złoto"
    ),
    "panel_requirement_pl": (
        "Panel NEON-a w grze oraz Dom NEON-a mają odwzorowywać ten wygląd: "
        "kula + dwa pierścienie + strumienie + graf QPY do przesuwania dotykiem."
    ),
}

PALETTE = {
    "background_dark": "#04101f",
    "background_circuit": "#061a33",
    "neon_blue": "#39c2ff",
    "neon_cyan": "#7fe7ff",
    "deep_blue": "#0b4f8a",
    "gold": "#ffb347",
    "gold_light": "#ffd27f",
    "brain_core": "#fff3d6",
    "text": "#eaf7ff",
    "muted": "#7fa8c9",
    "ring_a_retrospective": "#39c2ff",
    "ring_b_prospective": "#ffb347",
    "input_stream": "#7fe7ff",
    "output_stream": "#ffd27f",
    "gate": "#9fe8ff",
    "danger": "#ff7a59",
}


def _clamp(value, low=0.0, high=1.0):
    return max(low, min(high, float(value)))


def _hex_to_rgb(value):
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) for i in (0, 2, 4))


def _rgb_to_hex(rgb):
    return "#" + "".join(f"{max(0, min(255, int(round(c)))):02x}" for c in rgb)


def _blend(color_a, color_b, ratio):
    ratio = _clamp(ratio)
    a = _hex_to_rgb(color_a)
    b = _hex_to_rgb(color_b)
    return _rgb_to_hex(tuple(a[i] + (b[i] - a[i]) * ratio for i in range(3)))


def _screen_point(position, center, radius):
    """Rzut izometryczny punktu świata na znormalizowane współrzędne panelu."""
    if isinstance(position, dict):
        x = float(position.get("x", center.get("x", 0.0)))
        y = float(position.get("y", center.get("y", 0.0)))
        z = float(position.get("z", center.get("z", 0.0)))
    else:
        x = float(getattr(position, "x", center.get("x", 0.0)))
        y = float(getattr(position, "y", center.get("y", 0.0)))
        z = float(getattr(position, "z", center.get("z", 0.0)))
    radius = float(radius or 4500.0)
    nx = (x - float(center.get("x", 0.0))) / radius
    ny = (y - float(center.get("y", 0.0))) / radius
    nz = (z - float(center.get("z", 0.0))) / radius
    sx = 0.5 + 0.36 * (nx - 0.35 * ny)
    sy = 0.5 + 0.30 * (-nz + 0.25 * ny)
    return {"x": _round(_clamp(sx, 0.02, 0.98)), "y": _round(_clamp(sy, 0.02, 0.98)),
            "normalized": {"x": _round(nx), "y": _round(ny), "z": _round(nz)}}


def _sphere_render(sphere_dict, integration):
    center = sphere_dict.get("center") or {"x": 0.0, "y": 0.0, "z": 0.0}
    radius = float(sphere_dict.get("radius_m") or 4500.0)
    neurons = []
    by_id = {}
    for neuron in sphere_dict.get("neurons") or []:
        activation = _clamp(neuron.get("activation", 0.0))
        screen = _screen_point(neuron.get("position") or {}, center, radius)
        color = _blend(PALETTE["neon_blue"], PALETTE["gold"], activation)
        item = {
            "id": neuron.get("id"),
            "kind": neuron.get("kind"),
            "position": neuron.get("position"),
            "screen": screen,
            "activation": _round(activation),
            "radius_px": _round(2.0 + activation * 5.0, 3),
            "glow": _round(0.25 + activation * 0.75),
            "color": color,
            "core_color": PALETTE["brain_core"] if neuron.get("kind") == "neon_core" else color,
            "memory_trace": neuron.get("memory_trace"),
            "spherical": neuron.get("spherical"),
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
            "render": "glowing_point",
        }
        neurons.append(item)
        by_id[item["id"]] = item
    connections = []
    for connection in sphere_dict.get("connections") or []:
        source = connection.get("source") or connection.get("from")
        target = connection.get("target") or connection.get("to")
        weight = float(connection.get("weight", 0.0) or 0.0)
        source_point = (by_id.get(source) or {}).get("screen")
        target_point = (by_id.get(target) or {}).get("screen")
        connections.append({
            "source": source,
            "target": target,
            "from_screen": source_point,
            "to_screen": target_point,
            "weight": _round(weight),
            "bond_order": connection.get("bond_order"),
            "width_px": _round(0.5 + abs(weight) * 2.2, 3),
            "opacity": _round(_clamp(0.15 + abs(weight) * 0.75)),
            "color": PALETTE["gold"] if abs(weight) >= 0.7 else PALETTE["neon_blue"],
            "render": "luminous_line",
        })
    return {
        "center": center,
        "center_screen": {"x": 0.5, "y": 0.5},
        "radius_m": radius,
        "radius_screen": 0.34,
        "shells": sphere_dict.get("shells") or [],
        "neurons": neurons,
        "connections": connections,
        "neuron_count": len(neurons),
        "connection_count": len(connections),
        "integration": integration,
        "render_style": {
            "shape": "świetlista kula-mózg",
            "neurons": "świecące punkty (błękit -> złoto wraz z aktywacją)",
            "connections": "świetliste linie synaps",
            "blending": "additive",
            "bloom": True,
            "palette": {"blue": PALETTE["neon_blue"], "gold": PALETTE["gold"], "core": PALETTE["brain_core"]},
        },
    }


def _ring_render(rings):
    def render_ring(key, label, color, rx, ry, rotation):
        ring = rings.get(key) or {}
        markers = []
        items = ring.get("markers") or []
        total = max(1, len(items))
        for index, marker in enumerate(items):
            angle = math.radians((index / total) * 360.0 + float(ring.get("angle_deg", 0.0)))
            markers.append({
                "marker": copy.deepcopy(marker),
                "screen": {
                    "x": _round(0.5 + rx * math.cos(angle)),
                    "y": _round(0.5 + ry * math.sin(angle)),
                },
                "angle_deg": _round(math.degrees(angle) % 360.0),
                "color": color,
                "glow": 0.7,
            })
        return {
            "label_pl": label,
            "plane": ring.get("plane"),
            "direction": ring.get("direction"),
            "direction_pl": "przeciwnie do ruchu wskazówek zegara" if int(ring.get("direction", 0)) < 0 else "zgodnie z ruchem wskazówek zegara",
            "angle_deg": ring.get("angle_deg"),
            "ellipse": {"cx": 0.5, "cy": 0.5, "rx": rx, "ry": ry, "rotation_deg": rotation},
            "color": color,
            "markers": markers,
            "marker_count": len(markers),
            "raw": ring,
        }

    return {
        "ring_a": render_ring("ring_a", "Pierścień A — retrospektywny", PALETTE["ring_a_retrospective"], 0.44, 0.16, -18),
        "ring_b": render_ring("ring_b", "Pierścień B — prospektywny", PALETTE["ring_b_prospective"], 0.46, 0.19, 24),
        "perpendicular": rings.get("perpendicular"),
        "counter_rotating": rings.get("counter_rotating"),
        "angles_at_current_t": rings.get("angles_at_current_t"),
        "integration": rings.get("integration"),
        "note_pl": "Obrót pierścieni jest reprezentacją obliczeniową czasu, nie fizycznym cofaniem czasu.",
    }


def _stream(stream_id, direction, label, source, target, color, particles, epistemic_status, payload=None):
    return {
        "id": stream_id,
        "direction": direction,
        "label_pl": label,
        "from": source,
        "to": target,
        "color": color,
        "particles": int(particles),
        "speed": 0.6 if direction == "input" else 0.8,
        "epistemic_status": epistemic_status,
        "payload": copy.deepcopy(payload or {}),
        "render": "particle_stream",
    }


def _streams(state, projection, forecast, input_signals, metacognition, qpy_result, metrics):
    signals = input_signals or {}
    inputs = [
        _stream("input_world_signals", "input", "sygnały świata", {"x": 0.04, "y": 0.28}, {"x": 0.34, "y": 0.44},
                PALETTE["input_stream"], 42, EPISTEMIC_OBSERVED_FACT,
                {"metrics": metrics, "generation": int(state.get("generation", 0))}),
        _stream("input_deed", "input", "czyn gracza", {"x": 0.05, "y": 0.62}, {"x": 0.35, "y": 0.55},
                PALETTE["input_stream"], 26 if signals.get("deed") else 8, EPISTEMIC_OBSERVED_FACT,
                {"deed": signals.get("deed")}),
        _stream("input_emergent", "input", "zdarzenia emergentne", {"x": 0.12, "y": 0.88}, {"x": 0.42, "y": 0.62},
                PALETTE["neon_cyan"], 30, EPISTEMIC_OBSERVED_FACT,
                {"active_chains": len(((state.get("emergent") or {}).get("active_chains") or []))}),
        _stream("input_qpy", "input", "obiekty QPY / konflikty", {"x": 0.88, "y": 0.18}, {"x": 0.64, "y": 0.38},
                PALETTE["gate"], 22, EPISTEMIC_HYPOTHESIS,
                {"qpy_objects": len((qpy_result or {}).get("objects") or [])}),
    ]
    recommended = (projection or {}).get("recommended_variant") or {}
    gate = (metacognition or {}).get("action_gate") or {}
    outputs = [
        _stream("output_projection", "output", "rekomendacja projekcji", {"x": 0.62, "y": 0.42}, {"x": 0.96, "y": 0.3},
                PALETTE["output_stream"], 38, EPISTEMIC_PREDICTION,
                {"recommended_variant": recommended, "scenario_probabilities": (projection or {}).get("scenario_probabilities")}),
        _stream("output_forecast", "output", "prognoza NEON-a", {"x": 0.64, "y": 0.56}, {"x": 0.95, "y": 0.66},
                PALETTE["gold"], 30, EPISTEMIC_PREDICTION,
                {"highest_seismic_risk": (forecast or {}).get("highest_seismic_risk")}),
        _stream("output_self_critical", "output", "bramka samokrytyki", {"x": 0.5, "y": 0.68}, {"x": 0.5, "y": 0.94},
                PALETTE["gold_light"], 20, EPISTEMIC_HYPOTHESIS,
                {"action_gate": gate, "self_criticism_sentence": (metacognition or {}).get("self_criticism_sentence")}),
    ]
    return {"input": inputs, "output": outputs, "all": inputs + outputs}


def _circuit_background():
    traces = []
    for index in range(18):
        y = 0.06 + index * 0.052
        traces.append({
            "points": [{"x": 0.02, "y": _round(y)}, {"x": _round(0.18 + (index % 5) * 0.08), "y": _round(y)},
                       {"x": _round(0.3 + (index % 4) * 0.1), "y": _round(y + 0.03)}, {"x": 0.98, "y": _round(y + 0.03)}],
            "color": PALETTE["deep_blue"],
            "opacity": 0.28,
        })
    nodes = [{"x": _round(0.05 + (i % 9) * 0.11), "y": _round(0.08 + (i // 9) * 0.16), "color": PALETTE["neon_blue"], "opacity": 0.35}
             for i in range(45)]
    return {"background": PALETTE["background_dark"], "circuit": PALETTE["background_circuit"], "traces": traces, "nodes": nodes}


def _qpy_render(state, qpy_result, sphere_render):
    center = sphere_render.get("center") or {"x": 0.0, "y": 0.0, "z": 0.0}
    radius = float(sphere_render.get("radius_m") or 4500.0)
    objects = []
    by_id = {}
    for obj in (qpy_result or {}).get("objects") or []:
        position = obj.get("position") or {}
        screen = _screen_point(position, center, radius)
        # Obiekty sterujące rozkładamy czytelnie wokół kuli, zachowując pozycję świata.
        stage_offsets = {
            "WEJŚCIE INFORMACYJNE": (-0.34, -0.22),
            "Q-BRAIN CORE": (0.0, 0.0),
            "RETROSPEKCJA": (-0.3, 0.24),
            "PROSPEKCJA": (0.32, -0.24),
            "SELF-CRITICAL ENGINE": (0.3, 0.26),
            "WYNIK / DZIAŁANIE": (0.0, 0.36),
        }
        dx, dy = stage_offsets.get(obj.get("stage"), (0.0, 0.0))
        screen = {"x": _round(_clamp(screen["x"] + dx * 0.35, 0.03, 0.97)),
                  "y": _round(_clamp(screen["y"] + dy * 0.35, 0.03, 0.97)),
                  "normalized": screen.get("normalized")}
        item = {
            **copy.deepcopy(obj),
            "screen": screen,
            "editable": True,
            "touch": {
                "draggable": True,
                "connectable": True,
                "parameter_editor": True,
                "endpoints": {"move_or_parameters": "POST /qpy/node", "connect": "POST /qpy/edge"},
                "note_pl": "Marcus może przesuwać obiekt dotykiem, łączyć go z innymi i ustalać parametry; geometria = program.",
            },
            "color": PALETTE["gold"] if obj.get("object_type") in ("Gate", "Ring", "TimeNode") else PALETTE["neon_blue"],
            "shape": {
                "Sphere": "glowing_sphere", "Node": "glowing_point", "Link": "line", "Ring": "ellipse",
                "Vector": "arrow", "Gate": "rectangle_frame", "Field": "translucent_area", "TimeNode": "diamond",
            }.get(obj.get("object_type"), "glowing_point"),
        }
        objects.append(item)
        by_id[item.get("object_id")] = item
    links = []
    for link in (qpy_result or {}).get("links") or []:
        source = link.get("from") or link.get("source_id")
        target = link.get("to") or link.get("target_id")
        links.append({
            **copy.deepcopy(link),
            "from_screen": (by_id.get(source) or {}).get("screen"),
            "to_screen": (by_id.get(target) or {}).get("screen"),
            "color": PALETTE["neon_cyan"],
            "render": "qpy_relation_line",
        })
    gates = [obj for obj in objects if obj.get("object_type") == "Gate"]
    return {
        "object_table": copy.deepcopy(QPY_OBJECT_TABLE),
        "objects": objects,
        "links": links,
        "gates": gates,
        "control": (qpy_result or {}).get("control"),
        "outputs": (qpy_result or {}).get("outputs") or [],
        "stage_outputs": (qpy_result or {}).get("stage_outputs") or {},
        "principle": (qpy_result or {}).get("principle"),
        "touch_editing": {
            "enabled_for_admin": "Marcus",
            "operations": ["dodaj obiekt", "przesuń obiekt", "połącz obiekty", "ustaw parametry", "włącz/wyłącz obiekt"],
            "endpoints": ["POST /qpy/node", "POST /qpy/edge", "GET /qpy/program", "POST /qpy/evaluate", "GET /qpy/conflicts"],
            "self_critical": "zmiany przechodzą cykl SCI i trafiają do księgi odpowiedzialności",
        },
    }


def _planck_render(graph):
    planck = graph.get("planck_grid") or {}
    return {
        "virtual_planck_scale": virtual_planck_scale(),
        "game_scale": game_scale(),
        "grid_node_count": graph.get("planck_grid_node_count"),
        "grid_edge_count": graph.get("planck_grid_edge_count"),
        "lod_counts": planck.get("lod_counts"),
        "region_summaries": planck.get("region_summaries"),
        "cost_estimate": planck.get("cost_estimate"),
        "render": "adaptacyjna siatka neuronów: gęściej przy zdarzeniach, rzadziej w pustych obszarach",
    }


def render_svg(visualization, width=960, height=640):
    """Podgląd SVG odwzorowujący obraz Wiktora (kula + pierścienie + strumienie)."""
    visual = visualization.get("visual") or {}
    sphere = visual.get("sphere") or {}
    rings = visual.get("rings") or {}
    streams = (visual.get("streams") or {}).get("all") or []
    qpy = visual.get("qpy") or {}
    background = visual.get("circuit_background") or {}

    def px(point, fallback=(0.5, 0.5)):
        if not isinstance(point, dict):
            return fallback[0] * width, fallback[1] * height
        return float(point.get("x", fallback[0])) * width, float(point.get("y", fallback[1])) * height

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
        '<defs><radialGradient id="brain" cx="50%" cy="50%" r="50%">'
        f'<stop offset="0%" stop-color="{PALETTE["brain_core"]}"/><stop offset="35%" stop-color="{PALETTE["gold"]}"/>'
        f'<stop offset="75%" stop-color="{PALETTE["neon_blue"]}"/><stop offset="100%" stop-color="{PALETTE["deep_blue"]}"/>'
        '</radialGradient><filter id="glow"><feGaussianBlur stdDeviation="3" result="b"/>'
        '<feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>',
        f'<rect width="100%" height="100%" fill="{PALETTE["background_dark"]}"/>',
    ]
    for trace in background.get("traces") or []:
        points = " ".join(f'{px(p)[0]:.1f},{px(p)[1]:.1f}' for p in trace.get("points") or [])
        parts.append(f'<polyline points="{points}" fill="none" stroke="{trace.get("color")}" stroke-opacity="{trace.get("opacity")}" stroke-width="1"/>')
    for stream in streams:
        x1, y1 = px(stream.get("from"))
        x2, y2 = px(stream.get("to"))
        parts.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{stream.get("color")}" stroke-opacity="0.55" stroke-width="2" filter="url(#glow)"/>')
        parts.append(f'<circle cx="{x2:.1f}" cy="{y2:.1f}" r="3" fill="{stream.get("color")}" filter="url(#glow)"/>')
    for key in ("ring_a", "ring_b"):
        ring = rings.get(key) or {}
        ellipse = ring.get("ellipse") or {}
        cx, cy = px({"x": ellipse.get("cx", 0.5), "y": ellipse.get("cy", 0.5)})
        rx = float(ellipse.get("rx", 0.44)) * width
        ry = float(ellipse.get("ry", 0.16)) * height
        parts.append(
            f'<ellipse cx="{cx:.1f}" cy="{cy:.1f}" rx="{rx:.1f}" ry="{ry:.1f}" fill="none" '
            f'stroke="{ring.get("color")}" stroke-width="5" stroke-opacity="0.75" filter="url(#glow)" '
            f'transform="rotate({ellipse.get("rotation_deg", 0)} {cx:.1f} {cy:.1f})"/>')
        for marker in ring.get("markers") or []:
            x, y = px(marker.get("screen"))
            parts.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3.5" fill="{marker.get("color")}" filter="url(#glow)"/>')
    cx, cy = px(sphere.get("center_screen"))
    radius = float(sphere.get("radius_screen", 0.34)) * min(width, height)
    parts.append(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="{radius:.1f}" fill="url(#brain)" fill-opacity="0.32" stroke="{PALETTE["neon_cyan"]}" stroke-width="2" filter="url(#glow)"/>')
    for connection in sphere.get("connections") or []:
        x1, y1 = px(connection.get("from_screen"))
        x2, y2 = px(connection.get("to_screen"))
        parts.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{connection.get("color")}" stroke-opacity="{connection.get("opacity")}" stroke-width="{connection.get("width_px")}"/>')
    for neuron in sphere.get("neurons") or []:
        x, y = px(neuron.get("screen"))
        parts.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{neuron.get("radius_px")}" fill="{neuron.get("color")}" filter="url(#glow)"/>')
    for gate in qpy.get("gates") or []:
        x, y = px(gate.get("screen"))
        parts.append(f'<rect x="{x - 34:.1f}" y="{y - 22:.1f}" width="68" height="44" fill="none" stroke="{PALETTE["gate"]}" stroke-width="2" filter="url(#glow)"/>')
    for obj in qpy.get("objects") or []:
        x, y = px(obj.get("screen"))
        parts.append(f'<text x="{x + 6:.1f}" y="{y - 6:.1f}" fill="{PALETTE["text"]}" font-size="10" font-family="monospace">{obj.get("object_type")}:{obj.get("object_id")}</text>')
    parts.append(f'<text x="24" y="34" fill="{PALETTE["text"]}" font-size="20" font-family="monospace">Q-BRAIN 4D — kula + pierścienie + strumienie</text>')
    parts.append("</svg>")
    return "\n".join(parts)


def build_visualization(state, projection=None, forecast=None, contract=None,
                        include_qpy=True, include_counterfactuals=True,
                        input_signals=None, metacognition=None, include_svg=True):
    """Buduje dane wizualizacji Q-BRAIN zgodne z obrazem Wiktora (JSON + SVG)."""
    contract = _contract(contract)
    ensure_qbrain_state(state, contract=contract)
    retrospection = retrospection_report(state, contract=contract)
    sphere, integration = build_sphere(
        state, forecast=forecast, projection=projection,
        retrospection=retrospection, affinity_fn=species_region_affinity)
    rings = rings_state(
        state, projection=projection, forecast=forecast,
        contract=contract, center=sphere.center)
    graph = spatial_graph(state, include_qpy=include_qpy, include_planck_grid=True, contract=contract)
    spatial_memory = SpatialMemory(state, contract=contract)
    memory_map = spatial_memory.memory_map()
    episodic = EpisodicMemory(state, contract=contract)
    counterfactual = CounterfactualMemory(state, contract=contract)
    metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
    qpy_result = qpy_control_context(
        state, projection=projection, forecast=forecast, retrospection=retrospection,
        input_signals=input_signals, entropy=(projection or {}).get("entropy")) if include_qpy else {}

    region_rings = {}
    for region in state.get("regions", []):
        region_rings[region.get("region")] = rings_for_region(state, region.get("region"), contract=contract)

    sphere_dict = sphere.as_dict()
    sphere_render = _sphere_render(sphere_dict, integration)
    ring_render = _ring_render(rings)
    qpy_render = _qpy_render(state, qpy_result, sphere_render)
    streams = _streams(state, projection, forecast, input_signals, metacognition, qpy_result, metrics)
    visual = {
        "reference": VISUAL_REFERENCE,
        "palette": PALETTE,
        "background": PALETTE["background_dark"],
        "circuit_background": _circuit_background(),
        "sphere": sphere_render,
        "rings": ring_render,
        "streams": streams,
        "gates": qpy_render.get("gates") or [],
        "qpy": qpy_render,
        "planck_grid": _planck_render(graph),
        "entropy": entropy_summary(state),
        "backend": backend_status(),
        "self_critical": {
            "action_gate": (metacognition or {}).get("action_gate"),
            "meta_assessment": (metacognition or {}).get("meta_assessment"),
            "self_criticism_sentence": (metacognition or {}).get("self_criticism_sentence"),
            "principle": "Q-BRAIN nie ufa samemu sobie",
        },
        "dual_clock": dual_clock_context(state, contract=contract),
        "game_scale": game_scale(),
        "rendering_hints": {
            "camera": "isometric",
            "blending": "additive",
            "bloom": True,
            "particles": "strumienie danych jako cząstki błękitu (wejście) i złota (wyjście)",
            "panel_requirement_pl": VISUAL_REFERENCE["panel_requirement_pl"],
            "ue5_mapping": "UMG/Slate panel + Niagara particles; Dom NEON-a: kula-mózg, pierścienie i graf QPY w przestrzeni",
            "web_mapping": "Canvas/WebGL: świecąca kula, elipsy pierścieni, linie synaps, cząstki strumieni, prostokątne bramy QPY",
        },
    }

    visualization = {
        "ok": True,
        "model": MODEL_NAME,
        "release": MODEL_RELEASE,
        "implemented_variant": IMPLEMENTED_VARIANT,
        "definition": MODEL_DEFINITION,
        "fundamental_principle": FUNDAMENTAL_PRINCIPLE,
        "scientific_status": SCIENTIFIC_STATUS,
        "generation": int(state.get("generation", 0)),
        "epistemic_legend": EPISTEMIC_LEGEND,
        "visual_reference": VISUAL_REFERENCE,
        "palette": PALETTE,
        "visual": visual,
        "sphere": sphere_dict,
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
            "visual_reference": VISUAL_REFERENCE["description_pl"],
            "atom_model": "węzeł = atom (jądro + orbity), pole = chmura elektronowa, krawędź = wiązanie molekularne (rząd 1/2/3)",
            "rings": "Pierścień A (XY, retrospektywny) i Pierścień B (XZ, prospektywny) obracają się w przeciwnych kierunkach; obrót jest reprezentacją obliczeniową",
            "streams": "strumienie wejścia (błękit) niosą sygnały świata; strumienie wyjścia (złoto) niosą projekcje, prognozy i bramkę samokrytyki",
            "qpy_touch": "graf QPY: Marcus przesuwa obiekty dotykiem, łączy je i ustala parametry; zmiany przechodzą SCI i księgę",
            "epistemic_styles": "fakty rysowane linią ciągłą, predykcje przerywaną, hipotezy kropkowaną, kontrfaktyki jako duchy scenariuszy",
        },
    }
    if include_svg:
        visualization["svg_preview"] = render_svg(visualization)
    return visualization


def visualization_summary(visualization):
    """Krótki opis wizualizacji dla raportów i benchmarków."""
    sphere = visualization.get("sphere") or {}
    graph = visualization.get("spatial_graph") or {}
    rings = visualization.get("rings") or {}
    visual = visualization.get("visual") or {}
    qpy = visual.get("qpy") or {}
    streams = visual.get("streams") or {}
    return {
        "generation": visualization.get("generation"),
        "implemented_variant": visualization.get("implemented_variant"),
        "sphere_neurons": len(sphere.get("neurons") or []),
        "sphere_connections": len(sphere.get("connections") or []),
        "render_neurons": len(((visual.get("sphere") or {}).get("neurons") or [])),
        "render_connections": len(((visual.get("sphere") or {}).get("connections") or [])),
        "spatial_nodes": graph.get("node_count"),
        "spatial_edges": graph.get("edge_count"),
        "qpy_nodes": graph.get("qpy_node_count"),
        "qpy_objects": len(qpy.get("objects") or []),
        "qpy_links": len(qpy.get("links") or []),
        "qpy_gates": len(qpy.get("gates") or []),
        "input_streams": len(streams.get("input") or []),
        "output_streams": len(streams.get("output") or []),
        "planck_grid_nodes": graph.get("planck_grid_node_count"),
        "planck_grid_edges": graph.get("planck_grid_edge_count"),
        "ring_a_markers": len((rings.get("ring_a") or {}).get("markers") or []),
        "ring_b_markers": len((rings.get("ring_b") or {}).get("markers") or []),
        "counter_rotating": rings.get("counter_rotating"),
        "perpendicular": rings.get("perpendicular"),
        "palette": {"neon_blue": PALETTE["neon_blue"], "gold": PALETTE["gold"], "background_dark": PALETTE["background_dark"]},
        "svg_preview": bool(visualization.get("svg_preview")),
    }


def export_json(state, path=None, projection=None, forecast=None, contract=None,
                input_signals=None, metacognition=None):
    """Eksportuje wizualizację do JSON; przy podanej ścieżce zapisuje plik."""
    visualization = build_visualization(
        state, projection=projection, forecast=forecast, contract=contract,
        input_signals=input_signals, metacognition=metacognition)
    text = json.dumps(visualization, ensure_ascii=False, indent=2)
    if path:
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
    return {"ok": True, "path": path, "bytes": len(text.encode("utf-8")), "summary": visualization_summary(visualization)}


__all__ = [
    "build_visualization", "visualization_summary", "export_json", "render_svg",
    "EPISTEMIC_LEGEND", "PALETTE", "VISUAL_REFERENCE",
]
