#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Połączenia sieci Q-BRAIN 4D: synapsy z wagami i uczenie.

Połączenia mają geometrię i funkcję: łączą neurony regionów z neuronami
systemów (sejsmika, pogoda, gospodarka), gatunki z regionami powinowactwa,
regiony tej samej wyspy oraz wszystko z jądrem NEON-a. Wagi uczą się na
błędzie predykcji (porównanie projekcji z późniejszym stanem) regułą
hebbowską z zanikaniem — dynamiczna sieć v0.4 planu wersji. Uczenie zmienia
wyłącznie wagi modelu Q-BRAIN, nigdy statystyki ani postępy graczy.
"""

from __future__ import annotations

import copy
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    clamp_value as _clamp,
    island_of_region,
    round_value as _round,
)
from .activation import activation_derivative
from .neurons import Signal, build_neurons, build_planck_grid_neurons, collect_world_signals

WEIGHT_MIN, WEIGHT_MAX = -2.0, 2.0


@dataclass
class Connection:
    """Synapsa między neuronami: waga, plastyczność, historia zmian."""

    source: str
    target: str
    weight: float = 0.5
    plasticity: float = 0.1
    kind: str = "synapse"
    history: list = field(default_factory=list)

    def transmit(self, activation):
        return float(self.weight) * float(activation)

    def learn(self, delta, generation=0, reason="hebbian"):
        before = self.weight
        self.weight = _round(_clamp(self.weight + float(delta) * self.plasticity, WEIGHT_MIN, WEIGHT_MAX))
        self.history.append({
            "generation": int(generation),
            "weight_before": before,
            "weight_after": self.weight,
            "delta": _round(delta),
            "reason": reason,
        })
        self.history = self.history[-40:]
        return self.weight

    def bond_order(self):
        """Rząd wiązania atomowego QPY: siła wagi jako wiązanie 1/2/3."""
        strength = abs(self.weight)
        if strength >= 1.2:
            return 3
        if strength >= 0.6:
            return 2
        return 1

    def as_dict(self):
        return {
            "source": self.source,
            "target": self.target,
            "weight": self.weight,
            "plasticity": self.plasticity,
            "kind": self.kind,
            "bond_order": self.bond_order(),
            "history_length": len(self.history),
        }


class NeuralNetwork:
    """Dynamiczna sieć neuronów kuli obliczeniowej Q-BRAIN 4D."""

    def __init__(self, neurons=None, connections=None):
        self.neurons = neurons or {}
        self.connections = connections or []
        self.generation = 0
        self.forward_history = []

    def add_connection(self, source, target, weight=0.5, plasticity=0.1, kind="synapse"):
        if source not in self.neurons or target not in self.neurons or source == target:
            return None
        for existing in self.connections:
            if existing.source == source and existing.target == target:
                return existing
        connection = Connection(source, target, float(weight), float(plasticity), kind)
        self.connections.append(connection)
        return connection

    def incoming(self, neuron_id):
        return [c for c in self.connections if c.target == neuron_id]

    def outgoing(self, neuron_id):
        return [c for c in self.connections if c.source == neuron_id]

    def forward(self, signals=None, rounds=2, generation=0):
        """Propagacja sygnałów: wejścia świata + synapsy, przez ``rounds`` rund."""
        self.generation = int(generation)
        external = {}
        if signals:
            for region_key, region_signals in signals.items():
                if region_key.startswith("region:") and isinstance(region_signals, dict):
                    external[region_key] = region_signals
            for name, signal in (signals.get("species") or {}).items():
                external[f"species:{name}"] = {"fitness": signal}
            system_map = {
                "system:seismic": "seismic",
                "system:weather": "weather_event",
                "system:karma": "karma",
                "system:economy": "economy_scarcity",
                "system:portal": "portal_isolation",
                "system:emergent": "emergent_pressure",
            }
            for neuron_id, signal_key in system_map.items():
                signal = (signals.get("systems") or {}).get(signal_key)
                if signal is not None:
                    external[neuron_id] = {signal_key: signal}
            danger = (signals.get("systems") or {}).get("danger")
            if danger is not None:
                external["system:risk"] = {"danger": danger}
                external["system:rumor"] = {"danger": danger}
            # Neurony siatki Plancka otrzymują sygnały swojego regionu;
            # aktywacja propaguje dalej po połączeniach siatki (sąsiedzi/hub).
            for neuron_id, neuron in self.neurons.items():
                if neuron.kind != "planck_grid":
                    continue
                region_name = neuron.recall("region")
                region_signals = signals.get(f"region:{region_name}") if region_name else None
                if isinstance(region_signals, dict):
                    external[neuron_id] = region_signals

        activations = {nid: neuron.activation for nid, neuron in self.neurons.items()}
        effective_rounds = max(1, int(rounds))
        if any(n.kind == "planck_grid" for n in self.neurons.values()):
            effective_rounds = max(effective_rounds, 3)  # propagacja po siatce Plancka
        for round_index in range(effective_rounds):
            new_activations = {}
            for neuron_id, neuron in self.neurons.items():
                inputs = []
                for key, signal in (external.get(neuron_id) or {}).items():
                    weight = 1.4 if key in ("seismic", "danger", "fitness") else 1.0
                    if neuron.kind == "planck_grid":
                        weight *= 0.35  # siatka próbkuje region, nie zastępuje neuronu regionu
                    inputs.append((weight, signal))
                for connection in self.incoming(neuron_id):
                    source_activation = activations.get(connection.source, 0.0)
                    inputs.append((connection.weight, Signal(connection.source, source_activation, neuron.epistemic_status, generation)))
                new_activations[neuron_id] = neuron.update(inputs, generation=generation)
            activations = new_activations

        summary = self.summary()
        self.forward_history.append({
            "generation": int(generation),
            "rounds": int(effective_rounds),
            "core_activation": activations.get("neon_core"),
            "risk_activation": activations.get("system:risk"),
            "mean_activation": summary["mean_activation"],
            "planck_grid": summary.get("planck_grid"),
        })
        self.forward_history = self.forward_history[-60:]
        return activations

    def learn_from_error(self, errors_by_neuron, learning_rate=0.15, generation=0):
        """Uczenie wag na błędzie predykcji (delta rule z pochodną aktywacji).

        ``errors_by_neuron``: {neuron_id: błąd (rzeczywiste - przewidywane)}.
        Zwraca raport zmian wag — mierzalny wynik uczenia dla benchmarków.
        """
        changes = []
        for neuron_id, error in (errors_by_neuron or {}).items():
            neuron = self.neurons.get(neuron_id)
            if neuron is None:
                continue
            derivative = activation_derivative(neuron.activation_name, neuron.activation)
            for connection in self.incoming(neuron_id):
                source_activation = self.neurons[connection.source].activation
                delta = float(learning_rate) * float(error) * derivative * source_activation
                if abs(delta) < 1e-9:
                    continue
                before = connection.weight
                connection.learn(delta, generation=generation, reason="prediction_error")
                changes.append({
                    "source": connection.source,
                    "target": connection.target,
                    "weight_before": before,
                    "weight_after": connection.weight,
                    "error": _round(error),
                })
        return {
            "ok": True,
            "learning_rate": learning_rate,
            "changes": changes,
            "changed_connections": len(changes),
            "note": "Uczenie zmienia wyłącznie wagi Q-BRAIN, nigdy statystyki graczy.",
        }

    def hebbian_step(self, generation=0):
        """Krok hebbowski: neurony aktywne razem wzmacniają połączenie."""
        changes = 0
        for connection in self.connections:
            source = self.neurons[connection.source].activation
            target = self.neurons[connection.target].activation
            delta = (source * target - 0.25) * 0.05
            if abs(delta) > 1e-9:
                connection.learn(delta, generation=generation, reason="hebbian")
                changes += 1
        return {"ok": True, "changed_connections": changes}

    def planck_grid_summary(self):
        """Podsumowanie siatki neuronów Plancka: węzły, LOD, propagacja."""
        grid_neurons = [n for n in self.neurons.values() if n.kind == "planck_grid"]
        lod_counts = {}
        for neuron in grid_neurons:
            lod = str(neuron.recall("planck_lod") or "chunk")
            lod_counts[lod] = lod_counts.get(lod, 0) + 1
        grid_connections = [
            c for c in self.connections
            if c.kind.startswith("planck_grid") or c.source.startswith("grid:") or c.target.startswith("grid:")
        ]
        activations = [n.activation for n in grid_neurons]
        return {
            "grid_neuron_count": len(grid_neurons),
            "grid_connection_count": len(grid_connections),
            "lod_counts": lod_counts,
            "mean_grid_activation": _round(sum(activations) / len(activations)) if activations else 0.0,
            "max_grid_activation": _round(max(activations)) if activations else 0.0,
            "propagation": "aktywacja propaguje po połączeniach siatki (hub regionu, sąsiedzi Plancka, raport do regionu/systemów) w rundach forward",
            "adaptive_density": "gęściej przy zdarzeniach (sejsmika/zagrożenie/emergencja), rzadziej w spokojnych obszarach",
        }

    def summary(self):
        activations = [n.activation for n in self.neurons.values()]
        by_kind = {}
        for neuron in self.neurons.values():
            by_kind.setdefault(neuron.kind, []).append(neuron.activation)
        return {
            "neuron_count": len(self.neurons),
            "connection_count": len(self.connections),
            "mean_activation": _round(sum(activations) / len(activations)) if activations else 0.0,
            "max_activation": _round(max(activations)) if activations else 0.0,
            "core_activation": self.neurons["neon_core"].activation if "neon_core" in self.neurons else None,
            "risk_activation": self.neurons["system:risk"].activation if "system:risk" in self.neurons else None,
            "by_kind": {
                kind: {"count": len(values), "mean_activation": _round(sum(values) / len(values))}
                for kind, values in by_kind.items()
            },
            "strongest_connections": [
                c.as_dict() for c in sorted(self.connections, key=lambda c: abs(c.weight), reverse=True)[:8]
            ],
            "planck_grid": self.planck_grid_summary(),
        }

    def as_dict(self):
        return {
            "generation": self.generation,
            "neurons": [n.as_dict() for n in self.neurons.values()],
            "connections": [c.as_dict() for c in self.connections],
            "summary": self.summary(),
        }


def build_network(state, affinity_fn=None, include_planck_grid=True,
                  planck_density="adaptive", max_grid_neurons=160):
    """Buduje sieć kuli: neurony + synapsy o geometrii świata gry.

    Siatka neuronów Plancka dokłada neurony w węzłach wirtualnej siatki
    Plancka (adaptacyjna gęstość) oraz połączenia hub/sąsiedzi/raport,
    po których propaguje aktywacja.
    """
    neurons = build_neurons(state, affinity_fn=affinity_fn)
    grid_neurons = {}
    if include_planck_grid:
        grid_neurons = build_planck_grid_neurons(
            state, density=planck_density, max_nodes=int(max_grid_neurons))
        neurons.update(grid_neurons)
    network = NeuralNetwork(neurons=neurons)
    regions = state.get("regions", [])

    for region in regions:
        name = region.get("region")
        region_id = f"region:{name}"
        network.add_connection(region_id, "neon_core", 0.6, 0.08, "perception")
        network.add_connection("neon_core", region_id, 0.3, 0.05, "attention")
        network.add_connection(region_id, "system:seismic", 0.8 if int(region.get("seismic_activity", 0)) > 0 else 0.2, 0.1, "seismic_sense")
        network.add_connection(region_id, "system:weather", 0.5, 0.08, "weather_sense")
        network.add_connection(region_id, "system:economy", 0.4, 0.08, "economy_sense")
        network.add_connection(region_id, "system:risk", 0.7, 0.1, "risk_sense")

    # Regiony tej samej wyspy: sąsiedztwo przestrzenne (geometria ma funkcję).
    for index, region in enumerate(regions):
        island = island_of_region(region.get("region"), state)
        for other in regions[index + 1:]:
            if island_of_region(other.get("region"), state) == island:
                network.add_connection(f"region:{region['region']}", f"region:{other['region']}", 0.25, 0.05, "island_neighbor")
                network.add_connection(f"region:{other['region']}", f"region:{region['region']}", 0.25, 0.05, "island_neighbor")

    for species in state.get("species", []):
        species_id = f"species:{species.get('name')}"
        neuron = neurons.get(species_id)
        affinity_region = neuron.recall("affinity_region") if neuron else None
        if affinity_region:
            network.add_connection(f"region:{affinity_region}", species_id, 0.9, 0.12, "habitat")
            network.add_connection(species_id, f"region:{affinity_region}", 0.4, 0.08, "species_pressure")
        network.add_connection(species_id, "neon_core", 0.5, 0.08, "perception")
        network.add_connection(species_id, "system:emergent", 0.4, 0.08, "emergent_sense")

    for system in ("seismic", "weather", "karma", "rumor", "economy", "portal", "emergent", "risk"):
        network.add_connection(f"system:{system}", "neon_core", 0.7, 0.1, "system_report")
    network.add_connection("system:seismic", "system:risk", 0.9, 0.12, "risk_input")
    network.add_connection("system:karma", "system:rumor", 0.6, 0.1, "karma_rumor")
    network.add_connection("system:emergent", "system:risk", 0.5, 0.1, "emergent_risk")
    network.add_connection("system:portal", "system:economy", 0.5, 0.08, "isolation_economy")

    # Siatka neuronów Plancka: hub regionu, sąsiedzi siatki i raporty systemowe.
    if grid_neurons:
        from ..geometry.spatial_nodes import planck_grid_edges, planck_grid_nodes

        grid = planck_grid_nodes(state, density=planck_density, max_nodes=int(max_grid_neurons))
        node_to_neuron = {node.node_id: f"grid:{node.node_id}" for node in grid["nodes"]}
        for edge in planck_grid_edges(grid["nodes"]):
            source = node_to_neuron.get(edge.source, edge.source)
            target = node_to_neuron.get(edge.target, edge.target)
            network.add_connection(source, target, float(edge.weight), 0.06, edge.kind)
        for neuron_id, neuron in grid_neurons.items():
            activity = float(neuron.recall("activity_score") or 0.0)
            network.add_connection(neuron_id, "system:risk", _clamp(0.2 + activity * 0.5, 0.05, 0.8), 0.08, "planck_grid_risk")
            if activity >= 0.4:
                network.add_connection(neuron_id, "system:emergent", _clamp(activity * 0.6, 0.05, 0.7), 0.08, "planck_grid_emergent")
            network.add_connection(neuron_id, "neon_core", 0.25, 0.05, "planck_grid_perception")
    return network


def run_network(state, forecast=None, affinity_fn=None, rounds=2,
                include_planck_grid=True, planck_density="adaptive", max_grid_neurons=160):
    """Buduje sieć, propaguje sygnały świata i zwraca sieć + aktywacje."""
    network = build_network(
        state, affinity_fn=affinity_fn, include_planck_grid=include_planck_grid,
        planck_density=planck_density, max_grid_neurons=max_grid_neurons)
    signals = collect_world_signals(state, forecast=forecast)
    activations = network.forward(signals, rounds=rounds, generation=int(state.get("generation", 0)))
    return network, activations, signals


__all__ = ["Connection", "NeuralNetwork", "build_network", "run_network"]
