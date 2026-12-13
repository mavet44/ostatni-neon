#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Węzły przestrzenne Q-BRAIN 4D: integracja z QPY SPATIAL.

Węzły przestrzenne są atomami programu NEON-a: jądro polecenia, orbity
elektronów (geometry/rings.py), pole wpływu jako chmura elektronowa oraz
krawędzie jako wiązania molekularne. Ten moduł buduje graf przestrzenny
świata (regiony, wyspy, portale, wydarzenie, węzły QPY) i udostępnia go
kuli obliczeniowej oraz wizualizacji panelu NEON-a.
"""

from __future__ import annotations

import copy
import math
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    PLANCK_STATUS,
    Coordinate4D,
    clamp_value as _clamp,
    field_at_position,
    island_of_region,
    neon_house_position,
    planck_grid_index,
    planck_lod_level,
    quantize_coordinate4d,
    region_position,
    round_value as _round,
    spatial_distance_planck,
    virtual_planck_scale,
)
from .rings import orbits_for_node


@dataclass
class SpatialNode:
    """Węzeł przestrzenny: atom programu NEON-a w Q = (x, y, z, t)."""

    node_id: str
    kind: str
    position: Coordinate4D
    region: str | None = None
    radius_m: float = 300.0
    strength: float = 0.5
    priority: int = 50
    parameters: dict = field(default_factory=dict)
    epistemic_status: str = EPISTEMIC_OBSERVED_FACT

    def field_strength_at(self, point):
        """Siła pola węzła w punkcie: zanikanie z odległością od jądra."""
        distance = self.position.spatial_distance(point)
        if distance >= self.radius_m:
            return 0.0
        return _round(self.strength * (1.0 - distance / self.radius_m))

    def as_dict(self, with_orbits=True):
        data = {
            "id": self.node_id,
            "kind": self.kind,
            "position": self.position.as_dict(),
            "region": self.region,
            "island": self.position.island,
            "field_radius_m": _round(self.radius_m),
            "strength": _round(self.strength),
            "priority": int(self.priority),
            "parameters": copy.deepcopy(self.parameters),
            "epistemic_status": self.epistemic_status,
            "atom": {
                "nucleus": "jądro polecenia węzła",
                "electron_cloud_radius_m": _round(self.radius_m),
            },
        }
        if with_orbits:
            data["atom"]["orbits"] = [
                orbit.as_dict() for orbit in orbits_for_node(
                    {"position": {"x": self.position.x, "y": self.position.y, "z": self.position.z},
                     "field_radius_m": self.radius_m, "priority": self.priority, "region": self.region},
                    generation=self.position.t_generation,
                )
            ]
        return data


@dataclass
class SpatialEdge:
    """Krawędź grafu przestrzennego: wiązanie molekularne między atomami."""

    source: str
    target: str
    kind: str = "bond"
    weight: float = 0.5
    waypoints: list = field(default_factory=list)

    def bond_order(self):
        strength = abs(float(self.weight))
        if strength >= 1.2:
            return 3
        if strength >= 0.6:
            return 2
        return 1

    def as_dict(self):
        return {
            "source": self.source,
            "target": self.target,
            "kind": self.kind,
            "weight": _round(self.weight),
            "bond_order": self.bond_order(),
            "waypoints": copy.deepcopy(self.waypoints),
        }


def nodes_from_state(state, contract=None):
    """Węzły świata: jądro NEON-a, regiony, portale, wydarzenie, łańcuchy."""
    generation = int(state.get("generation", 0))
    timestamp = state.get("updated_at")
    nodes = []
    nodes.append(SpatialNode(
        node_id="neon_core",
        kind="neon_core",
        position=neon_house_position(generation, timestamp),
        region="BielskoBiala",
        radius_m=600.0,
        strength=1.0,
        priority=100,
        parameters={"role": "Dom NEON-a / jądro kuli obliczeniowej"},
    ))
    for region in state.get("regions", []):
        name = region.get("region")
        danger = int(region.get("danger", 0))
        seismic = int(region.get("seismic_activity", 0))
        strength = _clamp(0.3 + danger * 0.05 + seismic * 0.04, 0.0, 1.0)
        nodes.append(SpatialNode(
            node_id=f"region:{name}",
            kind="region",
            position=region_position(name, state, generation, timestamp),
            region=name,
            radius_m=750.0,
            strength=strength,
            priority=50 + danger * 3 + seismic * 2,
            parameters={
                "levels": {
                    field_name: int(region.get(field_name, 0))
                    for field_name in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")
                },
                "seismic": seismic > 0,
                "always_safe": seismic <= 0 and name in ("BielskoBiala", "Wroclaw"),
            },
        ))
    for portal in state.get("portals", []):
        from_region = portal.get("from_region")
        position = region_position(from_region, state, generation, timestamp).offset(dz=200.0) if from_region else neon_house_position(generation, timestamp)
        nodes.append(SpatialNode(
            node_id=f"portal:{portal.get('name')}",
            kind="portal",
            position=position,
            region=from_region,
            radius_m=250.0,
            strength=0.8 if portal.get("open", True) else 0.1,
            priority=70,
            parameters={
                "to_region": portal.get("to_region"),
                "open": bool(portal.get("open", True)),
                "closed_reason": portal.get("closed_reason", ""),
            },
        ))
    event = state.get("event") or {}
    if event.get("region"):
        nodes.append(SpatialNode(
            node_id=f"event:{event.get('title')}",
            kind="world_event",
            position=region_position(event["region"], state, generation, timestamp).offset(dz=350.0),
            region=event.get("region"),
            radius_m=900.0,
            strength=0.9 if event.get("seismic") else 0.6,
            priority=80,
            parameters={
                "title": event.get("title"),
                "seismic": bool(event.get("seismic")),
                "magnitude": event.get("magnitude"),
            },
        ))
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    for chain in emergent.get("active_chains", []):
        if not isinstance(chain, dict):
            continue
        scope = chain.get("scope") or {}
        region_name = scope.get("region") if isinstance(scope, dict) else None
        position = (
            region_position(region_name, state, generation, timestamp).offset(dz=450.0)
            if region_name else neon_house_position(generation, timestamp).offset(dz=450.0)
        )
        nodes.append(SpatialNode(
            node_id=f"emergent:{chain.get('id')}",
            kind="emergent_chain",
            position=position,
            region=region_name,
            radius_m=500.0,
            strength=float(chain.get("intensity", 0.0)),
            priority=65,
            parameters={"rule_id": chain.get("rule_id"), "scope": copy.deepcopy(scope)},
        ))
    return nodes


def _qpy_state(state):
    """Stan QPY bez mutowania świata: istniejący albo domyślny zbudowany lokalnie."""
    qpy = state.get("qpy_spatial")
    if isinstance(qpy, dict) and qpy.get("nodes"):
        return copy.deepcopy(qpy)
    try:
        import qpy_spatial as _qpy

        return _qpy.build_default_qpy_state(state)
    except Exception:
        return {"programs": [], "nodes": [], "edges": []}


def nodes_from_qpy(state):
    """Węzły programu QPY SPATIAL jako atomy Q-BRAIN (integracja QPY)."""
    generation = int(state.get("generation", 0))
    qpy = _qpy_state(state)
    nodes = []
    for node in qpy.get("nodes", []):
        if not isinstance(node, dict):
            continue
        position = node.get("position") or {}
        coord = Coordinate4D(
            x=float(position.get("x", 0.0)),
            y=float(position.get("y", 0.0)),
            z=float(position.get("z", 0.0)),
            t_generation=generation,
            t_timestamp=state.get("updated_at"),
            region=node.get("region"),
            island=island_of_region(node.get("region"), state),
        )
        parameters = copy.deepcopy(node.get("parameters") or {})
        parameters.update({
            "qpy_type": node.get("type"),
            "qpy_domain": node.get("domain"),
            "program_id": node.get("program_id"),
            "field_shape": node.get("field_shape"),
            "enabled": bool(node.get("enabled", True)),
            "condition": copy.deepcopy(node.get("condition") or {}),
            "time_window": copy.deepcopy(node.get("time_window") or {}),
            "qbrain": copy.deepcopy(node.get("qbrain") or {}),
        })
        nodes.append(SpatialNode(
            node_id=f"qpy:{node.get('id')}",
            kind="qpy_node",
            position=coord,
            region=node.get("region"),
            radius_m=float(node.get("field_radius_m", 300.0) or 300.0),
            strength=0.8 if node.get("enabled", True) else 0.1,
            priority=int(node.get("priority", 50) or 50),
            parameters=parameters,
        ))
    return nodes


def edges_from_qpy(state):
    """Krawędzie QPY jako wiązania molekularne grafu przestrzennego."""
    qpy = _qpy_state(state)
    edges = []
    for edge in qpy.get("edges", []):
        if not isinstance(edge, dict):
            continue
        geometry = edge.get("geometry") or {}
        edges.append(SpatialEdge(
            source=f"qpy:{edge.get('from')}",
            target=f"qpy:{edge.get('to')}",
            kind=f"qpy_{edge.get('type', 'bond')}",
            weight=float(edge.get("weight", 0.5) or 0.5),
            waypoints=copy.deepcopy(geometry.get("waypoints") or []),
        ))
    return edges


def _travel_edges(state):
    """Krawędzie podróży: mosty, trasy morskie i portale między regionami."""
    edges = []
    try:
        import archipelago as _archipelago

        for bridge in _archipelago.BRIDGES:
            edges.append(SpatialEdge(
                source=f"region:{bridge['from_region']}",
                target=f"region:{bridge['to_region']}",
                kind="bridge",
                weight=0.8,
            ))
        port_region = {p["id"]: p["region"] for p in _archipelago.PORTS}
        for route in _archipelago.SEA_ROUTES:
            source = port_region.get(route["from_port"])
            target = port_region.get(route["to_port"])
            if source and target:
                edges.append(SpatialEdge(
                    source=f"region:{source}",
                    target=f"region:{target}",
                    kind="sea_route",
                    weight=0.5,
                ))
    except Exception:
        pass
    for portal in state.get("portals", []):
        if portal.get("from_region") and portal.get("to_region"):
            edges.append(SpatialEdge(
                source=f"region:{portal['from_region']}",
                target=f"region:{portal['to_region']}",
                kind="portal",
                weight=1.4 if portal.get("open", True) else 0.1,
            ))
    return edges


def _region_activity_score(state, region):
    """Aktywność regionu dla adaptacyjnej gęstości siatki Plancka (0..1)."""
    danger = int(region.get("danger", 0)) / 10.0
    seismic = int(region.get("seismic_activity", 0)) / 10.0
    magic = int(region.get("magic_level", 0)) / 10.0
    neon = int(region.get("neon_level", 0)) / 10.0
    event = state.get("event") or {}
    event_bonus = 0.35 if event.get("region") == region.get("region") else 0.0
    if event.get("region") == region.get("region") and event.get("seismic"):
        event_bonus += 0.2
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    chain_bonus = 0.0
    for chain in emergent.get("active_chains", []):
        if isinstance(chain, dict) and (chain.get("scope") or {}).get("region") == region.get("region"):
            chain_bonus = max(chain_bonus, float(chain.get("intensity", 0.0)) * 0.3)
    return _round(_clamp(0.3 * danger + 0.3 * seismic + 0.12 * magic + 0.08 * neon + event_bonus + chain_bonus, 0.0, 1.0))


def adaptive_planck_density(state, region, density="adaptive"):
    """Adaptacyjna gęstość siatki neuronów: gęściej przy zdarzeniach, rzadziej w pustce."""
    score = _region_activity_score(state, region)
    if density == "sparse":
        return {"lod": "district", "grid_size": 1, "activity_score": score,
                "reason": "tryb rzadki: tylko węzeł centralny regionu"}
    if density == "dense":
        grid_size = 5 if score >= 0.45 else 3
        return {"lod": "voxel", "grid_size": grid_size, "activity_score": score,
                "reason": "tryb gęsty: woksele i siatka 3x3/5x5 dla dokładności pól"}
    if density == "planck":
        grid_size = 5 if score >= 0.35 else 3
        return {"lod": "microcell", "grid_size": grid_size, "activity_score": score,
                "reason": "tryb mikrokomórek: najdokładniejsza siatka obliczeniowa gry"}
    # adaptive
    if score >= 0.65:
        return {"lod": "microcell", "grid_size": 5, "activity_score": score,
                "reason": "hotspot zdarzeń: mikrokomórki Plancka i siatka 5x5"}
    if score >= 0.4:
        return {"lod": "voxel", "grid_size": 3, "activity_score": score,
                "reason": "aktywny region: woksele i siatka 3x3"}
    if score >= 0.18:
        return {"lod": "chunk", "grid_size": 3, "activity_score": score,
                "reason": "umiarkowana aktywność: chunki i siatka 3x3"}
    return {"lod": "district", "grid_size": 1, "activity_score": score,
            "reason": "pusty/spokojny obszar: rzadka siatka dla wydajności"}


def _grid_offsets(grid_size, cell_m, region_size_m=1500.0):
    if grid_size <= 1:
        return [(0.0, 0.0)]
    span = min(region_size_m * 0.72, cell_m * (grid_size - 1) * 8)
    # Rozstaw węzłów w regionie jest wielokrotnością komórki LOD, więc każdy
    # węzeł leży dokładnie na siatce Plancka danego poziomu.
    spacing = max(cell_m, round(span / max(1, grid_size - 1) / cell_m) * cell_m)
    start = -spacing * (grid_size - 1) / 2.0
    return [(start + i * spacing, start + j * spacing)
            for i in range(grid_size) for j in range(grid_size)]


def planck_grid_nodes(state, density="adaptive", max_nodes=320):
    """Węzły siatki neuronów na wirtualnej siatce Plancka (adaptacyjna gęstość)."""
    generation = int(state.get("generation", 0))
    timestamp = state.get("updated_at")
    nodes = []
    lod_counts = {}
    region_summaries = {}
    for region in state.get("regions", []):
        name = region.get("region")
        density_info = adaptive_planck_density(state, region, density=density)
        level = planck_lod_level(density_info["lod"])
        center = quantize_coordinate4d(
            region_position(name, state, generation, timestamp), lod=density_info["lod"])
        offsets = _grid_offsets(density_info["grid_size"], float(level["cell_m"]))
        region_nodes = []
        for index, (dx, dy) in enumerate(offsets):
            if len(nodes) >= int(max_nodes):
                break
            position = quantize_coordinate4d(center.offset(dx=dx, dy=dy, dz=25.0), lod=density_info["lod"])
            grid = planck_grid_index(position, lod=density_info["lod"])
            node = SpatialNode(
                node_id=f"planck:{name}:{grid['ix']}:{grid['iy']}:{grid['iz']}",
                kind="planck_grid_node",
                position=position,
                region=name,
                radius_m=float(level["cell_m"]) * 2.0,
                strength=_clamp(0.25 + density_info["activity_score"] * 0.65, 0.0, 1.0),
                priority=45 + int(density_info["activity_score"] * 40),
                parameters={
                    "planck_grid": grid,
                    "lod": density_info["lod"],
                    "density": density,
                    "activity_score": density_info["activity_score"],
                    "density_reason": density_info["reason"],
                    "grid_index_in_region": index,
                    "levels": {
                        field_name: int(region.get(field_name, 0))
                        for field_name in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")
                    },
                    "neuron_role": "węzeł siatki neuronów Q-BRAIN na wirtualnej siatce Plancka",
                },
            )
            nodes.append(node)
            region_nodes.append(node.node_id)
            lod_counts[density_info["lod"]] = lod_counts.get(density_info["lod"], 0) + 1
        region_summaries[name] = {
            "lod": density_info["lod"],
            "grid_size": density_info["grid_size"],
            "node_count": len(region_nodes),
            "activity_score": density_info["activity_score"],
            "reason": density_info["reason"],
        }
        if len(nodes) >= int(max_nodes):
            break
    return {"nodes": nodes, "lod_counts": lod_counts, "regions": region_summaries,
            "density": density, "max_nodes": int(max_nodes)}


def planck_grid_edges(grid_nodes):
    """Połączenia między węzłami siatki Plancka: sąsiedzi siatki + hub regionu."""
    edges = []
    by_region = {}
    for node in grid_nodes:
        by_region.setdefault(node.region, []).append(node)
    for region_name, nodes in by_region.items():
        # Hub regionu łączy siatkę z neuronem regionu kuli.
        for node in nodes:
            edges.append(SpatialEdge(
                source=f"region:{region_name}", target=node.node_id,
                kind="planck_grid_hub", weight=0.45))
            edges.append(SpatialEdge(
                source=node.node_id, target=f"region:{region_name}",
                kind="planck_grid_report", weight=0.35))
        # Sąsiedzi siatki: połączenia do najbliższych węzłów w regionie.
        for node in nodes:
            ranked = sorted(
                (other for other in nodes if other.node_id != node.node_id),
                key=lambda other: node.position.spatial_distance(other.position))
            for other in ranked[:2]:
                distance = spatial_distance_planck(node.position, other.position, lod=node.parameters.get("lod", "chunk"))
                weight = _clamp(0.75 - distance["euclidean_m"] / 3000.0, 0.1, 0.75)
                edges.append(SpatialEdge(
                    source=node.node_id, target=other.node_id,
                    kind="planck_grid_neighbor", weight=weight,
                    waypoints=[{"distance_m": distance["euclidean_m"],
                                "distance_planck_lengths": distance["euclidean_planck_lengths"]}]))
    return edges


def planck_neuron_grid(state, density="adaptive", max_nodes=320):
    """Pełna siatka neuronów Plancka: węzły, połączenia, koszt i pola próbek."""
    grid = planck_grid_nodes(state, density=density, max_nodes=max_nodes)
    nodes = grid["nodes"]
    edges = planck_grid_edges(nodes)
    # Pola próbek: dokładne pole regionu w węźle siatki (test trafności siatki).
    sources = []
    for region in state.get("regions", []):
        sources.append({
            "id": f"region:{region.get('region')}",
            "position": region_position(region.get("region"), state, int(state.get("generation", 0)), state.get("updated_at")),
            "strength": _clamp(0.2 + int(region.get("danger", 0)) * 0.05 + int(region.get("seismic_activity", 0)) * 0.04, 0.0, 1.0),
            "radius_m": 1500.0,
        })
    samples = []
    for node in nodes[:40]:
        field = field_at_position(node.position, sources, falloff="linear", lod=node.parameters.get("lod", "chunk"))
        samples.append({"node_id": node.node_id, "region": node.region,
                        "field_value": field["field_value"], "lod": node.parameters.get("lod")})
    estimated_operations = len(nodes) * 8 + len(edges) * 3
    return {
        "ok": True,
        "model": "Siatka neuronów na wirtualnej siatce Plancka",
        "status": PLANCK_STATUS,
        "virtual_planck_scale": virtual_planck_scale(),
        "density": density,
        "nodes": [n.as_dict(with_orbits=False) for n in nodes],
        "edges": [e.as_dict() for e in edges],
        "node_count": len(nodes),
        "edge_count": len(edges),
        "lod_counts": grid["lod_counts"],
        "regions": grid["regions"],
        "field_samples": samples,
        "cost_estimate": {
            "nodes": len(nodes),
            "edges": len(edges),
            "estimated_operations": estimated_operations,
            "relative_cost": _round(estimated_operations / 1000.0, 3),
            "note": "koszt rośnie z gęstością siatki; adaptacyjna gęstość ogranicza koszt w pustych obszarach",
        },
    }


def spatial_graph(state, include_qpy=True, contract=None, include_planck_grid=True, planck_density="adaptive"):
    """Pełny graf przestrzenny: węzły świata + QPY + krawędzie podróży i wiązań."""
    nodes = nodes_from_state(state, contract=contract)
    edges = _travel_edges(state)
    for region in state.get("regions", []):
        edges.append(SpatialEdge(
            source="neon_core",
            target=f"region:{region['region']}",
            kind="perception",
            weight=0.6,
        ))
    qpy_nodes = []
    qpy_edges = []
    if include_qpy:
        qpy_nodes = nodes_from_qpy(state)
        qpy_edges = edges_from_qpy(state)
        nodes.extend(qpy_nodes)
        edges.extend(qpy_edges)
        for node in qpy_nodes:
            if node.region:
                edges.append(SpatialEdge(
                    source=node.node_id,
                    target=f"region:{node.region}",
                    kind="qpy_field",
                    weight=0.7,
                ))
    planck_grid = None
    planck_nodes = []
    planck_edges = []
    if include_planck_grid:
        planck_grid = planck_neuron_grid(state, density=planck_density)
        # Węzły/krawędzie siatki są częścią grafu przestrzennego, ale ich
        # pełny opis (koszt, LOD, próbki pól) zwracamy osobno w planck_grid.
        grid = planck_grid_nodes(state, density=planck_density)
        planck_nodes = grid["nodes"]
        planck_edges = planck_grid_edges(planck_nodes)
        nodes.extend(planck_nodes)
        edges.extend(planck_edges)
    return {
        "ok": True,
        "generation": int(state.get("generation", 0)),
        "nodes": [n.as_dict() for n in nodes],
        "edges": [e.as_dict() for e in edges],
        "node_count": len(nodes),
        "edge_count": len(edges),
        "qpy_node_count": len(qpy_nodes),
        "qpy_edge_count": len(qpy_edges),
        "planck_grid_node_count": len(planck_nodes),
        "planck_grid_edge_count": len(planck_edges),
        "planck_grid": planck_grid,
        "virtual_planck_scale": virtual_planck_scale(),
        "atom_model": "węzeł = atom (jądro polecenia + orbity elektronów), pole = chmura elektronowa, krawędź = wiązanie molekularne",
    }


def nearest_nodes(state, point, limit=5, include_qpy=True):
    """Najbliższe węzły przestrzenne punktu Q (z siłą pola w punkcie)."""
    graph_nodes = nodes_from_state(state)
    if include_qpy:
        graph_nodes.extend(nodes_from_qpy(state))
    ranked = []
    for node in graph_nodes:
        ranked.append({
            "id": node.node_id,
            "kind": node.kind,
            "region": node.region,
            "distance_m": _round(node.position.spatial_distance(point)),
            "field_strength": node.field_strength_at(point),
            "priority": node.priority,
        })
    ranked.sort(key=lambda item: item["distance_m"])
    return ranked[: int(limit)]


def qpy_conflicts(state):
    """Konflikty pól QPY wykryte przez QPY SPATIAL (dla metapoznania)."""
    try:
        import qpy_spatial as _qpy

        working = copy.deepcopy(state)
        return _qpy.detect_conflicts(working)
    except Exception as exc:  # pragma: no cover
        return [{"kind": "qpy_unavailable", "severity": "warning", "description": str(exc)}]


__all__ = [
    "SpatialNode", "SpatialEdge", "nodes_from_state", "nodes_from_qpy",
    "edges_from_qpy", "spatial_graph", "nearest_nodes", "qpy_conflicts",
    "adaptive_planck_density", "planck_grid_nodes", "planck_grid_edges",
    "planck_neuron_grid",
]
