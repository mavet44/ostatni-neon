#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Centralna kula obliczeniowa Q-BRAIN 4D (specyfikacja Wiktora).

Kula jest centrum integracji informacji NEON-a: przestrzenną siecią neuronów
o współrzędnych XYZ, stanie aktywacji, pamięci, połączeniach i historii
zmian. Kula integruje historię (Pierścień A), teraźniejszość (bieżący stan
S(x, y, z, t)) i scenariusze (Pierścień B) w jeden mierzalny stan poznawczy.
Geometria ma funkcję: odległość neuronu od jądra koduje warstwę przetwarzania
(percepcja bliżej powierzchni, integracja bliżej jądra), a powłoki kuli
odpowiadają horyzontom czasu t.
"""

from __future__ import annotations

import copy
import math
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    Coordinate4D,
    clamp_value as _clamp,
    neon_house_position,
    region_position,
    round_value as _round,
    transform_region_to_unit_sphere,
)
from ..core.state_engine import calculate_metrics
from ..neural_network.connections import NeuralNetwork, run_network
from ..neural_network.neurons import collect_world_signals


@dataclass
class CognitiveSphere:
    """Kula obliczeniowa: jądro NEON-a, powłoki czasu, neurony i integracja."""

    center: Coordinate4D
    radius: float = 4500.0
    generation: int = 0
    network: NeuralNetwork | None = None
    history: list = field(default_factory=list)

    def shells(self):
        """Powłoki kuli jako horyzonty t: percepcja, pamięć, projekcja."""
        return [
            {"name": "perception", "radius": _round(self.radius), "t_role": "bieżący stan S(x,y,z,t)", "epistemic_status": EPISTEMIC_OBSERVED_FACT},
            {"name": "memory", "radius": _round(self.radius * 0.66), "t_role": "historia stanów (Pierścień A)", "epistemic_status": EPISTEMIC_OBSERVED_FACT},
            {"name": "projection", "radius": _round(self.radius * 0.33), "t_role": "scenariusze przyszłości (Pierścień B)", "epistemic_status": EPISTEMIC_PREDICTION},
            {"name": "core", "radius": _round(self.radius * 0.12), "t_role": "jądro integracji NEON-a", "epistemic_status": EPISTEMIC_OBSERVED_FACT},
        ]

    def contains(self, point):
        return self.center.spatial_distance(point) <= self.radius

    def distance_to_surface(self, point):
        return _round(self.radius - self.center.spatial_distance(point))

    def project_to_surface(self, point):
        return transform_region_to_unit_sphere(point, self.center, self.radius)

    def spherical_coordinates(self, point):
        dx, dy, dz = point.x - self.center.x, point.y - self.center.y, point.z - self.center.z
        radius = math.sqrt(dx * dx + dy * dy + dz * dz)
        theta = math.degrees(math.atan2(dy, dx)) if radius else 0.0
        phi = math.degrees(math.acos(_clamp(dz / radius, -1.0, 1.0))) if radius else 0.0
        return {
            "radius_m": _round(radius),
            "theta_deg": _round(theta),
            "phi_deg": _round(phi),
            "shell": self.shell_of(point),
        }

    def shell_of(self, point):
        distance = self.center.spatial_distance(point)
        if distance <= self.radius * 0.12:
            return "core"
        if distance <= self.radius * 0.33:
            return "projection"
        if distance <= self.radius * 0.66:
            return "memory"
        return "perception"

    def neuron_positions(self):
        if self.network is None:
            return []
        return [
            {
                "id": neuron.neuron_id,
                "kind": neuron.kind,
                "position": neuron.position.as_dict(),
                "spherical": self.spherical_coordinates(neuron.position),
                "activation": neuron.activation,
                "memory_trace": neuron.memory_trace,
            }
            for neuron in self.network.neurons.values()
        ]

    def integrate(self, state, forecast=None, projection=None, retrospection=None, affinity_fn=None):
        """Integruje historię + teraźniejszość + scenariusze w stan kuli."""
        self.generation = int(state.get("generation", 0))
        if self.network is None:
            self.network, activations, signals = run_network(
                state, forecast=forecast, affinity_fn=affinity_fn)
        else:
            signals = collect_world_signals(state, forecast=forecast)
            activations = self.network.forward(signals, rounds=2, generation=self.generation)
        metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
        integration = {
            "generation": self.generation,
            "center": self.center.as_dict(),
            "radius_m": _round(self.radius),
            "shells": self.shells(),
            "present": {
                "metrics": metrics,
                "event": copy.deepcopy(state.get("event")),
                "epistemic_status": EPISTEMIC_OBSERVED_FACT,
            },
            "history": {
                "comparison": (retrospection or {}).get("comparison"),
                "strongest_trends": ((retrospection or {}).get("trends") or {}).get("strongest_trends", []),
                "causal_hypotheses": (retrospection or {}).get("causal_hypotheses", []),
                "epistemic_status": EPISTEMIC_OBSERVED_FACT,
            },
            "scenarios": {
                "recommended_variant": (projection or {}).get("recommended_variant"),
                "scenario_probabilities": (projection or {}).get("scenario_probabilities", []),
                "decision_reason": (projection or {}).get("decision_reason"),
                "epistemic_status": EPISTEMIC_PREDICTION,
            },
            "neural": self.network.summary(),
            "activations": {key: _round(value) for key, value in activations.items()},
            "integration_note": (
                "Kula integruje historię (Pierścień A), teraźniejszość (stan S(x,y,z,t)) "
                "i scenariusze (Pierścień B); scenariusze pozostają predykcjami, nie faktami."
            ),
        }
        self.history.append({
            "generation": self.generation,
            "core_activation": integration["neural"].get("core_activation"),
            "risk_activation": integration["neural"].get("risk_activation"),
            "mean_activation": integration["neural"].get("mean_activation"),
            "metrics_risk": metrics.get("risk"),
            "recommended_variant": (integration["scenarios"]["recommended_variant"] or {}).get("name"),
        })
        self.history = self.history[-60:]
        return integration

    def as_dict(self):
        return {
            "center": self.center.as_dict(),
            "radius_m": _round(self.radius),
            "generation": self.generation,
            "shells": self.shells(),
            "neurons": self.neuron_positions(),
            "connections": [c.as_dict() for c in self.network.connections] if self.network else [],
            "history": copy.deepcopy(self.history),
            "role": "centrum integracji informacji: przestrzenna sieć neuronów XYZ z aktywacją, pamięcią, połączeniami i historią zmian",
        }


def sphere_from_state(state, network=None, affinity_fn=None):
    """Buduje kulę dla stanu: środek ważony aktywnością regionów, promień świata."""
    generation = int(state.get("generation", 0))
    timestamp = state.get("updated_at")
    weighted_x = weighted_y = weighted_z = weight_sum = 0.0
    max_distance = 0.0
    core = neon_house_position(generation, timestamp)
    for region in state.get("regions", []):
        position = region_position(region.get("region"), state, generation, timestamp)
        weight = 1.0 + int(region.get("neon_level", 0)) + int(region.get("magic_level", 0))
        weighted_x += position.x * weight
        weighted_y += position.y * weight
        weighted_z += position.z * weight
        weight_sum += weight
        max_distance = max(max_distance, core.spatial_distance(position))
    if weight_sum:
        center = Coordinate4D(
            x=weighted_x / weight_sum,
            y=weighted_y / weight_sum,
            z=weighted_z / weight_sum + 250.0,
            t_generation=generation,
            t_timestamp=timestamp,
            region="BielskoBiala",
            island="South",
        )
    else:
        center = core
    radius = max(1500.0, max_distance + 750.0)
    sphere = CognitiveSphere(center=center, radius=radius, generation=generation, network=network)
    return sphere


def build_sphere(state, forecast=None, projection=None, retrospection=None, affinity_fn=None):
    """Kula + integracja poznawcza dla bieżącego stanu (v0.1 -> v1.0)."""
    sphere = sphere_from_state(state, affinity_fn=affinity_fn)
    integration = sphere.integrate(
        state, forecast=forecast, projection=projection,
        retrospection=retrospection, affinity_fn=affinity_fn)
    return sphere, integration


__all__ = ["CognitiveSphere", "sphere_from_state", "build_sphere"]
