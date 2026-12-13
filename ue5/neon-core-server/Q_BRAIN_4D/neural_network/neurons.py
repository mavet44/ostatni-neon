#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Neurony Q-BRAIN 4D: jednostki przetwarzania sygnałów systemów świata.

Każdy neuron ma współrzędne XYZ w kuli obliczeniowej (regiony na swoich
środkach QPY, gatunki przy regionach powinowactwa, systemy wokół jądra
NEON-a), stan aktywacji, pamięć śladu (trace) oraz historię zmian aktywacji.
Sygnały wejściowe pochodzą z systemów świata: poziomów regionów, fitness
gatunków, sejsmiki, pogody/wydarzenia, karmy, plotki, gospodarki i portali.
Każdy sygnał niesie status epistemiczny — obserwacje świata są faktami,
sygnały z projekcji są predykcjami.
"""

from __future__ import annotations

import copy
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    Coordinate4D,
    clamp_value as _clamp,
    neon_house_position,
    region_position,
    round_value as _round,
)
from .activation import apply_activation, normalize_fitness, normalize_level

NEURON_HISTORY_MAX = 60


@dataclass
class Signal:
    """Sygnał wejściowy neuronu z etykietą epistemiczną."""

    source: str
    value: float
    epistemic_status: str = EPISTEMIC_OBSERVED_FACT
    generation: int = 0

    def as_dict(self):
        return {
            "source": self.source,
            "value": _round(self.value),
            "epistemic_status": self.epistemic_status,
            "generation": int(self.generation),
        }


@dataclass
class Neuron:
    """Neuron kuli obliczeniowej: pozycja XYZ, aktywacja, pamięć, historia."""

    neuron_id: str
    kind: str
    position: Coordinate4D
    activation_name: str = "sigmoid"
    bias: float = 0.0
    activation: float = 0.0
    memory_trace: float = 0.0
    memory: dict = field(default_factory=dict)
    history: list = field(default_factory=list)
    epistemic_status: str = EPISTEMIC_OBSERVED_FACT

    def weighted_sum(self, inputs):
        """inputs: lista (waga, Signal) albo (waga, wartość)."""
        total = float(self.bias)
        for weight, signal in inputs:
            value = signal.value if isinstance(signal, Signal) else float(signal)
            total += float(weight) * float(value)
        return total

    def update(self, inputs, generation=0, decay=0.82):
        """Aktualizuje aktywację z wejść i zapisuje historię zmian."""
        before = self.activation
        raw = self.weighted_sum(inputs)
        self.activation = _round(apply_activation(self.activation_name, raw))
        # Pamięć śladu: wykładniczo zanikająca pamięć aktywacji neuronu.
        self.memory_trace = _round(_clamp(self.memory_trace * decay + self.activation * (1.0 - decay), -1.0, 1.0))
        self.history.append({
            "generation": int(generation),
            "activation_before": before,
            "activation_after": self.activation,
            "raw_input": _round(raw),
            "memory_trace": self.memory_trace,
            "epistemic_status": self.epistemic_status,
        })
        self.history = self.history[-NEURON_HISTORY_MAX:]
        return self.activation

    def remember(self, key, value, generation=0):
        self.memory[key] = {"value": copy.deepcopy(value), "generation": int(generation)}

    def recall(self, key, default=None):
        record = self.memory.get(key)
        return copy.deepcopy(record["value"]) if record else default

    def planck_grid(self):
        """Węzeł wirtualnej siatki Plancka, na którym leży neuron."""
        lod = "microcell"
        record = self.memory.get("planck_lod")
        if isinstance(record, dict) and record.get("value"):
            lod = str(record["value"])
        return self.position.planck_indices(lod=lod)

    def as_dict(self):
        return {
            "id": self.neuron_id,
            "kind": self.kind,
            "position": self.position.as_dict(),
            "planck_grid": self.planck_grid(),
            "activation_function": self.activation_name,
            "bias": _round(self.bias),
            "activation": self.activation,
            "memory_trace": self.memory_trace,
            "memory_keys": sorted(self.memory.keys()),
            "history_length": len(self.history),
            "last_change": copy.deepcopy(self.history[-1]) if self.history else None,
            "epistemic_status": self.epistemic_status,
        }


def _region_signals(state, region):
    generation = int(state.get("generation", 0))
    return {
        "neon": Signal(f"region:{region['region']}:neon_level", normalize_level(region.get("neon_level")), EPISTEMIC_OBSERVED_FACT, generation),
        "magic": Signal(f"region:{region['region']}:magic_level", normalize_level(region.get("magic_level")), EPISTEMIC_OBSERVED_FACT, generation),
        "danger": Signal(f"region:{region['region']}:danger", normalize_level(region.get("danger")), EPISTEMIC_OBSERVED_FACT, generation),
        "vegetation": Signal(f"region:{region['region']}:vegetation", normalize_level(region.get("vegetation")), EPISTEMIC_OBSERVED_FACT, generation),
        "seismic": Signal(f"region:{region['region']}:seismic_activity", normalize_level(region.get("seismic_activity")), EPISTEMIC_OBSERVED_FACT, generation),
    }


def collect_world_signals(state, forecast=None):
    """Sygnały systemów świata dla sieci: fakty z obserwacji, predykcje z prognozy."""
    generation = int(state.get("generation", 0))
    signals = {}
    regions = state.get("regions", [])
    for region in regions:
        signals[f"region:{region['region']}"] = _region_signals(state, region)
    species_signals = {}
    for species in state.get("species", []):
        species_signals[species.get("name")] = Signal(
            f"species:{species.get('name')}:fitness",
            normalize_fitness(species.get("fitness")),
            EPISTEMIC_OBSERVED_FACT,
            generation,
        )
    signals["species"] = species_signals

    event = state.get("event") or {}
    seismic_values = [normalize_level(r.get("seismic_activity")) for r in regions]
    danger_values = [normalize_level(r.get("danger")) for r in regions]
    vegetation_values = [normalize_level(r.get("vegetation")) for r in regions]
    magic_values = [normalize_level(r.get("magic_level")) for r in regions]
    neon_values = [normalize_level(r.get("neon_level")) for r in regions]

    def avg(values):
        return sum(values) / len(values) if values else 0.0

    karma_players = ((state.get("karma") or {}).get("players") or {})
    karma_values = []
    for record in karma_players.values():
        if isinstance(record, dict):
            karma_values.append(float(record.get("karma", 0.0)))
    portals = state.get("portals", [])
    closed_portals = sum(1 for p in portals if not p.get("open", True))
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    chains = [c for c in emergent.get("active_chains", []) if isinstance(c, dict)]

    systems = {
        "seismic": Signal("system:seismic", max(seismic_values) if seismic_values else 0.0, EPISTEMIC_OBSERVED_FACT, generation),
        "danger": Signal("system:danger", avg(danger_values), EPISTEMIC_OBSERVED_FACT, generation),
        "vegetation": Signal("system:vegetation", avg(vegetation_values), EPISTEMIC_OBSERVED_FACT, generation),
        "magic": Signal("system:magic", avg(magic_values), EPISTEMIC_OBSERVED_FACT, generation),
        "neon": Signal("system:neon", avg(neon_values), EPISTEMIC_OBSERVED_FACT, generation),
        "weather_event": Signal(
            "system:weather_event",
            1.0 if event.get("title") == "Burza neonowa" else (0.7 if event.get("seismic") else 0.3),
            EPISTEMIC_OBSERVED_FACT,
            generation,
        ),
        "karma": Signal(
            "system:karma",
            _clamp(0.5 + (sum(karma_values) / len(karma_values) / 200.0 if karma_values else 0.0), 0.0, 1.0),
            EPISTEMIC_OBSERVED_FACT,
            generation,
        ),
        "portal_isolation": Signal(
            "system:portal_isolation",
            (closed_portals / len(portals)) if portals else 0.0,
            EPISTEMIC_OBSERVED_FACT,
            generation,
        ),
        "emergent_pressure": Signal(
            "system:emergent_pressure",
            max([float(c.get("intensity", 0.0)) for c in chains], default=0.0),
            EPISTEMIC_OBSERVED_FACT,
            generation,
        ),
        "economy_scarcity": Signal(
            "system:economy_scarcity",
            _clamp(1.0 - avg(vegetation_values), 0.0, 1.0),
            EPISTEMIC_OBSERVED_FACT,
            generation,
        ),
    }
    if forecast:
        weather = (forecast.get("weather") or {}).get("probabilities") or {}
        systems["forecast_neon_storm"] = Signal(
            "forecast:NeonStorm", float(weather.get("NeonStorm", 0.0)), EPISTEMIC_PREDICTION, generation)
        risk = (forecast.get("uncertainty") or {}).get("avg_projection_uncertainty")
        if risk is not None:
            systems["forecast_uncertainty"] = Signal(
                "forecast:uncertainty", float(risk), EPISTEMIC_PREDICTION, generation)
    signals["systems"] = systems
    signals["generation"] = generation
    return signals


def build_neurons(state, affinity_fn=None):
    """Buduje neurony kuli: jądro NEON-a, regiony, gatunki i systemy."""
    generation = int(state.get("generation", 0))
    timestamp = state.get("updated_at")
    neurons = {}
    core = Neuron(
        neuron_id="neon_core",
        kind="core",
        position=neon_house_position(generation, timestamp),
        activation_name="sigmoid",
        bias=0.1,
    )
    core.remember("role", "centrum integracji informacji kuli obliczeniowej", generation)
    neurons[core.neuron_id] = core

    for region in state.get("regions", []):
        name = region.get("region")
        neuron = Neuron(
            neuron_id=f"region:{name}",
            kind="region",
            position=region_position(name, state, generation, timestamp),
            activation_name="sigmoid",
            bias=-0.4,
        )
        neuron.remember("island", neuron.position.island, generation)
        neuron.remember("levels", {
            field: int(region.get(field, 0))
            for field in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")
        }, generation)
        neurons[neuron.neuron_id] = neuron

    for species in state.get("species", []):
        best_region = None
        if affinity_fn is not None and state.get("regions"):
            best_region = max(state["regions"], key=lambda r: affinity_fn(species, r))
        position = (
            region_position(best_region["region"], state, generation, timestamp).offset(dz=150.0)
            if best_region else neon_house_position(generation, timestamp).offset(dz=300.0)
        )
        neuron = Neuron(
            neuron_id=f"species:{species.get('name')}",
            kind="species",
            position=position,
            activation_name="sigmoid",
            bias=-0.2,
        )
        neuron.remember("traits", list(species.get("traits", [])), generation)
        neuron.remember("affinity_region", best_region["region"] if best_region else None, generation)
        neurons[neuron.neuron_id] = neuron

    system_positions = {
        "seismic": (-600.0, 0.0, 500.0),
        "weather": (600.0, 0.0, 500.0),
        "karma": (0.0, 600.0, 500.0),
        "rumor": (0.0, -600.0, 500.0),
        "economy": (-600.0, 600.0, 500.0),
        "portal": (600.0, 600.0, 500.0),
        "emergent": (-600.0, -600.0, 500.0),
        "risk": (600.0, -600.0, 500.0),
    }
    core_pos = neon_house_position(generation, timestamp)
    for system, (dx, dy, dz) in system_positions.items():
        neuron = Neuron(
            neuron_id=f"system:{system}",
            kind="system",
            position=core_pos.offset(dx=dx, dy=dy, dz=dz),
            activation_name="threshold" if system == "risk" else "sigmoid",
            bias=-0.3,
        )
        neurons[neuron.neuron_id] = neuron
    return neurons


def build_planck_grid_neurons(state, density="adaptive", max_nodes=160):
    """Neurony rozmieszczone w węzłach wirtualnej siatki Plancka.

    Gęstość jest adaptacyjna: więcej neuronów przy zdarzeniach (sejsmika,
    zagrożenie, łańcuchy emergentne), mniej w spokojnych obszarach.
    Pozycje neuronów są kwantowane do siatki Plancka poziomu LOD regionu.
    """
    from ..geometry.spatial_nodes import planck_grid_nodes

    generation = int(state.get("generation", 0))
    grid = planck_grid_nodes(state, density=density, max_nodes=int(max_nodes))
    neurons = {}
    for node in grid["nodes"]:
        activity = float(node.parameters.get("activity_score", 0.0))
        neuron = Neuron(
            neuron_id=f"grid:{node.node_id}",
            kind="planck_grid",
            position=node.position,
            activation_name="threshold" if activity >= 0.65 else "sigmoid",
            bias=-0.55 + activity * 0.35,
        )
        neuron.remember("region", node.region, generation)
        neuron.remember("planck_lod", node.parameters.get("lod", "chunk"), generation)
        neuron.remember("planck_grid", node.parameters.get("planck_grid"), generation)
        neuron.remember("activity_score", activity, generation)
        neuron.remember("density_reason", node.parameters.get("density_reason"), generation)
        neuron.remember("levels", node.parameters.get("levels"), generation)
        neurons[neuron.neuron_id] = neuron
    return neurons


__all__ = [
    "Signal", "Neuron", "collect_world_signals", "build_neurons",
    "build_planck_grid_neurons", "NEURON_HISTORY_MAX",
]
