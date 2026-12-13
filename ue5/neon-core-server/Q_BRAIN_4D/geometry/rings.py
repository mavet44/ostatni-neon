#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Pierścienie czasowe Q-BRAIN 4D (specyfikacja Wiktora).

Dwa prostopadłe pierścienie obracają się w przeciwnych kierunkach:
- Pierścień A (retrospektywny, płaszczyzna XY): analiza wcześniejszych
  stanów, przyczyn, błędów i wcześniejszych decyzji.
- Pierścień B (prospektywny, płaszczyzna XZ): symulacja przyszłych stanów,
  scenariusze i prawdopodobieństwa.

Obrót jest reprezentacją obliczeniową kolejności przetwarzania w zmiennej
``t`` — nie fizycznym cofaniem czasu. Kula (geometry/sphere.py) integruje
historię z Pierścienia A, teraźniejszość i scenariusze z Pierścienia B.
Pierścienie pełnią też rolę orbit elektronów w atomowej wizualizacji QPY.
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
    round_value as _round,
)
from ..time_engine.retrospection import retrospection_report
from ..time_engine.temporal_state import timeline_entries


@dataclass
class TemporalRing:
    """Pierścień czasowy: płaszczyzna, kierunek obrotu, markery stanów."""

    ring_id: str
    name_pl: str
    plane: str  # "XY" albo "XZ" — pierścienie są prostopadłe
    direction: int  # +1 prospektywny, -1 retrospektywny (przeciwne kierunki)
    radius: float = 3000.0
    angular_speed_deg: float = 30.0  # stopnie na pokolenie t
    phase_deg: float = 0.0
    markers: list = field(default_factory=list)

    def angle_at(self, generation):
        """Kąt obrotu pierścienia w indeksie stanu t (reprezentacja obliczeniowa)."""
        return _round((self.phase_deg + self.direction * self.angular_speed_deg * int(generation)) % 360.0)

    def point_at(self, generation, center=None, radius=None):
        """Punkt na pierścieniu dla pokolenia t, w płaszczyźnie pierścienia."""
        center = center or Coordinate4D()
        radius = float(radius if radius is not None else self.radius)
        angle = math.radians(self.angle_at(generation))
        if self.plane == "XY":
            return Coordinate4D(
                x=center.x + radius * math.cos(angle),
                y=center.y + radius * math.sin(angle),
                z=center.z,
                t_generation=int(generation),
                t_timestamp=center.t_timestamp,
            )
        return Coordinate4D(
            x=center.x + radius * math.cos(angle),
            y=center.y,
            z=center.z + radius * math.sin(angle),
            t_generation=int(generation),
            t_timestamp=center.t_timestamp,
        )

    def points(self, generations, center=None, radius=None):
        return [self.point_at(g, center=center, radius=radius).as_dict() for g in generations]

    def add_marker(self, generation, label, kind, epistemic_status, data=None):
        marker = {
            "generation": int(generation),
            "angle_deg": self.angle_at(generation),
            "label": label,
            "kind": kind,
            "epistemic_status": epistemic_status,
            "data": copy.deepcopy(data or {}),
        }
        self.markers.append(marker)
        return marker

    def as_dict(self, center=None):
        return {
            "id": self.ring_id,
            "name_pl": self.name_pl,
            "plane": self.plane,
            "direction": self.direction,
            "direction_pl": "prospektywny (w przód t)" if self.direction > 0 else "retrospektywny (wstecz t)",
            "radius_m": _round(self.radius),
            "angular_speed_deg_per_generation": self.angular_speed_deg,
            "markers": copy.deepcopy(self.markers),
            "rotation_note": "Obrót jest reprezentacją obliczeniową przetwarzania w zmiennej t, nie fizycznym cofaniem czasu.",
        }


def retrospective_ring(state, generations_back=5, contract=None, center=None):
    """Pierścień A: markery przeszłości — stany, przyczyny, błędy, decyzje."""
    ring = TemporalRing(
        ring_id="ring_a_retrospective",
        name_pl="Pierścień A — retrospektywny",
        plane="XY",
        direction=-1,
        radius=3000.0,
        angular_speed_deg=30.0,
    )
    report = retrospection_report(state, generations_back=generations_back, contract=contract)
    for entry in timeline_entries(state, contract=contract):
        generation = entry.get("t", {}).get("generation", 0)
        kind = entry.get("kind")
        if kind == "snapshot":
            ring.add_marker(
                generation,
                f"Snapshot pokolenia {generation} ({entry.get('reason')})",
                "snapshot",
                EPISTEMIC_OBSERVED_FACT,
                {"metrics_risk": (entry.get("metrics") or {}).get("risk")},
            )
        elif kind == "deed_event":
            ring.add_marker(
                generation,
                f"Czyn {entry.get('deed')} gracza {entry.get('player')}",
                "deed",
                EPISTEMIC_OBSERVED_FACT,
                {"region": entry.get("region"), "fate_path": entry.get("fate_path")},
            )
        elif kind == "historical_log":
            ring.add_marker(
                generation,
                str(entry.get("note") or entry.get("event") or "wpis historyczny")[:120],
                "historical_log",
                EPISTEMIC_OBSERVED_FACT,
                {"chosen_variant": entry.get("chosen_variant")},
            )
    for decision in report.get("past_decisions", []):
        ring.add_marker(
            decision.get("generation", state.get("generation", 0)),
            f"Decyzja ewolucji: wariant {(decision.get('recommended_variant') or {}).get('name')}",
            "past_decision",
            EPISTEMIC_OBSERVED_FACT,
            {"decision_reason": decision.get("decision_reason")},
        )
    for error in report.get("responsibility_errors", []):
        ring.add_marker(
            state.get("generation", 0),
            f"Błąd decyzji {error.get('decision_id')}: {error.get('class')}",
            "error",
            EPISTEMIC_OBSERVED_FACT,
            {"severity": error.get("severity"), "description": error.get("description")},
        )
    for hypothesis in report.get("causal_hypotheses", []):
        ring.add_marker(
            state.get("generation", 0),
            hypothesis.get("text", "")[:120],
            "causal_hypothesis",
            hypothesis.get("epistemic_status", "hypothesis"),
            {"basis": hypothesis.get("basis"), "confidence": hypothesis.get("confidence")},
        )
    ring.markers.sort(key=lambda m: (m["generation"], m["kind"]))
    return ring, report


def prospective_ring(state, projection=None, forecast=None, contract=None, center=None):
    """Pierścień B: markery scenariuszy przyszłości z prawdopodobieństwami."""
    ring = TemporalRing(
        ring_id="ring_b_prospective",
        name_pl="Pierścień B — prospektywny",
        plane="XZ",
        direction=1,
        radius=3000.0,
        angular_speed_deg=30.0,
        phase_deg=90.0,
    )
    current_generation = int(state.get("generation", 0))
    if projection:
        probabilities = {
            p.get("index"): p.get("probability")
            for p in projection.get("scenario_probabilities", [])
        }
        for variant in projection.get("variants", []):
            for point in variant.get("points", []):
                ring.add_marker(
                    point.get("generation", current_generation),
                    f"Scenariusz {variant.get('name')}: pokolenie {point.get('generation')}",
                    "scenario_point",
                    EPISTEMIC_PREDICTION,
                    {
                        "variant_index": variant.get("index"),
                        "scenario_probability": probabilities.get(variant.get("index")),
                        "uncertainty": point.get("uncertainty"),
                        "risk": (point.get("metrics") or {}).get("risk"),
                        "event": (point.get("event") or {}).get("title"),
                        "rejected": variant.get("rejected"),
                    },
                )
        recommended = projection.get("recommended_variant") or {}
        ring.add_marker(
            current_generation + int(projection.get("horizon_generations", 5)),
            f"Rekomendowany scenariusz: {recommended.get('name')}",
            "recommended_scenario",
            EPISTEMIC_PREDICTION,
            {"decision_score": recommended.get("decision_score"), "max_risk": recommended.get("max_risk")},
        )
    if forecast:
        for item in forecast.get("highest_seismic_risk", [])[:3]:
            ring.add_marker(
                current_generation + int(forecast.get("horizon_generations", 5)),
                f"Prognoza sejsmiczna: {item.get('region_pl')} ({item.get('probability_any_quake')})",
                "seismic_forecast",
                EPISTEMIC_PREDICTION,
                {"probability_strong_quake": item.get("probability_strong_quake"), "risk_level": item.get("risk_level")},
            )
        for migration in forecast.get("species_migrations", []):
            if float(migration.get("movement_likelihood", 0)) >= 0.4:
                ring.add_marker(
                    current_generation + int(forecast.get("horizon_generations", 5)),
                    f"Migracja: {migration.get('species')} -> {migration.get('projected_region_pl')}",
                    "migration_forecast",
                    EPISTEMIC_PREDICTION,
                    {"movement_likelihood": migration.get("movement_likelihood"), "mode": migration.get("migration_mode")},
                )
    ring.markers.sort(key=lambda m: (m["generation"], m["kind"]))
    return ring


def rings_state(state, projection=None, forecast=None, contract=None, center=None):
    """Oba pierścienie + ich integracja w kuli (historia + scenariusze)."""
    ring_a, report = retrospective_ring(state, contract=contract, center=center)
    ring_b = prospective_ring(state, projection=projection, forecast=forecast, contract=contract, center=center)
    generation = int(state.get("generation", 0))
    return {
        "ok": True,
        "current_generation": generation,
        "perpendicular": ring_a.plane != ring_b.plane,
        "counter_rotating": ring_a.direction == -ring_b.direction,
        "ring_a": ring_a.as_dict(center=center),
        "ring_b": ring_b.as_dict(center=center),
        "angles_at_current_t": {
            "ring_a_deg": ring_a.angle_at(generation),
            "ring_b_deg": ring_b.angle_at(generation),
        },
        "integration": {
            "history_markers": len(ring_a.markers),
            "scenario_markers": len(ring_b.markers),
            "causal_hypotheses": report.get("causal_hypotheses", []),
            "note": "Kula integruje historię (A), teraźniejszość i scenariusze (B); obrót pierścieni jest reprezentacją obliczeniową, nie cofaniem czasu.",
        },
        "retrospection": report,
    }


@dataclass
class OrbitRing:
    """Orbita elektronowa atomu QPY: wizualizacja pola węzła przestrzennego."""

    center: Coordinate4D
    radius: float
    inclination_deg: float = 0.0
    phase_deg: float = 0.0
    electrons: int = 2

    def point_at(self, angle_deg):
        angle = math.radians(float(angle_deg) + self.phase_deg)
        inclination = math.radians(self.inclination_deg)
        x = self.center.x + self.radius * math.cos(angle)
        y = self.center.y + self.radius * math.sin(angle) * math.cos(inclination)
        z = self.center.z + self.radius * math.sin(angle) * math.sin(inclination)
        return Coordinate4D(x=x, y=y, z=z, t_generation=self.center.t_generation, region=self.center.region, island=self.center.island)

    def electron_points(self):
        if self.electrons <= 0:
            return []
        return [self.point_at(i * 360.0 / self.electrons).as_dict() for i in range(self.electrons)]

    def as_dict(self):
        return {
            "center": self.center.as_dict(),
            "radius_m": _round(self.radius),
            "inclination_deg": self.inclination_deg,
            "phase_deg": self.phase_deg,
            "electrons": self.electrons,
            "electron_points": self.electron_points(),
        }


def orbits_for_node(node, generation=0):
    """Orbity atomowe węzła QPY: promienie i nachylenia z priorytetu i pola."""
    position = node.get("position") if isinstance(node, dict) else None
    if isinstance(position, dict):
        center = Coordinate4D(
            x=float(position.get("x", 0.0)), y=float(position.get("y", 0.0)), z=float(position.get("z", 0.0)),
            t_generation=int(generation), region=node.get("region"),
        )
    else:
        center = Coordinate4D(t_generation=int(generation), region=(node or {}).get("region") if isinstance(node, dict) else None)
    field_radius = float((node or {}).get("field_radius_m", 300.0) or 300.0)
    priority = int((node or {}).get("priority", 50) or 50)
    shells = 1 + (1 if priority >= 60 else 0) + (1 if priority >= 85 else 0)
    orbits = []
    for index in range(shells):
        orbits.append(OrbitRing(
            center=center,
            radius=field_radius * (0.35 + 0.3 * index),
            inclination_deg=30.0 * index,
            phase_deg=45.0 * index,
            electrons=2 + 2 * index,
        ))
    return orbits


def rings_for_region(state, region_name, contract=None):
    """Pierścienie pól regionu: neon, magia i sejsmika jako orbity wizualizacji."""
    from ..core.coordinate_system import region_position

    region = next((r for r in state.get("regions", []) if r.get("region") == region_name), None)
    if region is None:
        return []
    center = region_position(region_name, state, int(state.get("generation", 0)), state.get("updated_at"))
    rings = []
    for index, (field_name, inclination) in enumerate((("neon_level", 0.0), ("magic_level", 45.0), ("seismic_activity", 90.0))):
        level = int(region.get(field_name, 0))
        rings.append({
            "field": field_name,
            "level": level,
            "orbit": OrbitRing(
                center=center,
                radius=200.0 + 80.0 * level,
                inclination_deg=inclination,
                phase_deg=30.0 * index,
                electrons=max(1, level),
            ).as_dict(),
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    return rings


__all__ = [
    "TemporalRing", "retrospective_ring", "prospective_ring", "rings_state",
    "OrbitRing", "orbits_for_node", "rings_for_region",
]
