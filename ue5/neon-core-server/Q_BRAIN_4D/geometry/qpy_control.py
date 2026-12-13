#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""QPY SPATIAL jako język sterowania Q-BRAIN 4D.

Zasada Wiktora: każdy obiekt przestrzenny jest jednocześnie strukturą danych
i operatorem obliczeniowym. Admin Marcus może przesuwać obiekty, łączyć je
i ustalać parametry — ten sam algorytm działa niezależnie od układu
przestrzennego (geometria = program). Program QPY jest grafem obiektów
sterującym kanonicznym cyklem Q-BRAIN: wejście -> core -> retrospekcja ->
prospekcja -> self-critical -> działanie.

Obiekty:
- Sphere — centralny stan
- Node — jednostka informacji
- Link — relacja
- Ring — proces cykliczny
- Vector — kierunek przepływu
- Gate — warunek logiczny
- Field — obszar oddziaływania
- TimeNode — stan w określonym kroku
"""

from __future__ import annotations

import copy
import math
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    Coordinate4D,
    clamp_value as _clamp,
    game_scale,
    neon_house_position,
    region_position,
    round_value as _round,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state

QPY_OBJECT_TABLE = [
    {"object_type": "Sphere", "role_pl": "Centralny stan", "operation_pl": "integruje stan, historię i scenariusze w centrum Q-BRAIN"},
    {"object_type": "Node", "role_pl": "Jednostka informacji", "operation_pl": "czyta sygnał świata (region, gatunek, metryka) i zwraca wartość aktywacji"},
    {"object_type": "Link", "role_pl": "Relacja", "operation_pl": "przenosi aktywację między obiektami z wagą i tłumieniem odległości"},
    {"object_type": "Ring", "role_pl": "Proces cykliczny", "operation_pl": "wykonuje proces cykliczny retrospekcji/prospekcji w zmiennej t"},
    {"object_type": "Vector", "role_pl": "Kierunek przepływu", "operation_pl": "kieruje przepływ aktywacji zgodnie z wektorem kierunku"},
    {"object_type": "Gate", "role_pl": "Warunek logiczny", "operation_pl": "ocenia warunek na metryce i otwiera/blokuje przepływ oraz parametry predykcji"},
    {"object_type": "Field", "role_pl": "Obszar oddziaływania", "operation_pl": "stosuje oddziaływanie w obszarze (siła pola zależy od geometrii)"},
    {"object_type": "TimeNode", "role_pl": "Stan w określonym kroku", "operation_pl": "przechowuje/zwraca stan świata w kroku t (snapshot albo punkt scenariusza)"},
]
QPY_OBJECT_TYPES = {item["object_type"] for item in QPY_OBJECT_TABLE}
QPY_STAGE_ORDER = [
    "WEJŚCIE INFORMACYJNE",
    "Q-BRAIN CORE",
    "RETROSPEKCJA",
    "PROSPEKCJA",
    "SELF-CRITICAL ENGINE",
    "WYNIK / DZIAŁANIE",
]

_LEGACY_TO_OBJECT = {
    "gate": "Gate",
    "field": "Field",
    "path": "Vector",
    "forecast": "TimeNode",
    "memory": "Node",
    "sensor": "Node",
    "rule": "Node",
    "action": "Node",
    "quest": "Node",
    "sphere": "Sphere",
    "node": "Node",
    "link": "Link",
    "ring": "Ring",
    "vector": "Vector",
    "time_node": "TimeNode",
    "timenode": "TimeNode",
}


def _position_dict(raw, generation=0):
    if isinstance(raw, Coordinate4D):
        return raw
    raw = raw if isinstance(raw, dict) else {}
    # QPY API używa x/y/z w metrach; Coordinate4D.as_dict używa x_m/y_m/z_m.
    return Coordinate4D(
        x=float(raw.get("x", raw.get("x_m", 0.0)) or 0.0),
        y=float(raw.get("y", raw.get("y_m", 0.0)) or 0.0),
        z=float(raw.get("z", raw.get("z_m", 0.0)) or 0.0),
        t_generation=int(raw.get("t_generation", generation) or generation),
        t_timestamp=raw.get("t_timestamp") or raw.get("timestamp"),
        region=raw.get("region"),
        island=raw.get("island"),
    )


def _metric_value(context, metric):
    if not metric:
        return None
    metrics = context.get("metrics") or {}
    if metric in metrics:
        return metrics.get(metric)
    if metric == "risk":
        return metrics.get("risk")
    if metric == "entropy":
        entropy = context.get("entropy") or {}
        return entropy.get("observed_entropy") or (entropy.get("measurement") or {}).get("observed_entropy")
    if metric == "seismic_activity":
        region = context.get("region") or "Krakow"
        for item in (context.get("state") or {}).get("regions", []):
            if item.get("region") == region:
                return int(item.get("seismic_activity", 0))
    if metric == "decision_score":
        projection = context.get("projection") or {}
        return (projection.get("recommended_variant") or {}).get("decision_score")
    if metric == "max_risk":
        projection = context.get("projection") or {}
        return (projection.get("recommended_variant") or {}).get("max_risk")
    return context.get(metric)


def _compare(value, operator, threshold):
    if value is None:
        return False
    try:
        value = float(value)
        threshold = float(threshold)
    except (TypeError, ValueError):
        return False
    if operator in ("<=", "lte"):
        return value <= threshold
    if operator in ("<", "lt"):
        return value < threshold
    if operator in (">=", "gte"):
        return value >= threshold
    if operator in (">", "gt"):
        return value > threshold
    if operator in ("==", "eq"):
        return value == threshold
    if operator in ("!=", "ne"):
        return value != threshold
    return value <= threshold


@dataclass
class QPYObject:
    """Baza obiektu QPY: dane przestrzenne + operacja obliczeniowa."""

    object_id: str
    object_type: str
    name: str = ""
    position: Coordinate4D = field(default_factory=Coordinate4D)
    region: str | None = None
    stage: str = "Q-BRAIN CORE"
    priority: int = 50
    enabled: bool = True
    parameters: dict = field(default_factory=dict)
    source: str = "QPY control"
    last_output: dict | None = None

    def move(self, position):
        self.position = _position_dict(position, generation=self.position.t_generation)
        if isinstance(position, dict) and position.get("region"):
            self.region = position.get("region")
        return self

    def set_parameters(self, parameters, replace=False):
        if replace:
            self.parameters = copy.deepcopy(parameters or {})
        else:
            self.parameters.update(copy.deepcopy(parameters or {}))
        return self

    def as_dict(self):
        role = next((i["role_pl"] for i in QPY_OBJECT_TABLE if i["object_type"] == self.object_type), self.object_type)
        operation = next((i["operation_pl"] for i in QPY_OBJECT_TABLE if i["object_type"] == self.object_type), "")
        return {
            "id": self.object_id,
            "object_type": self.object_type,
            "role_pl": role,
            "operation_pl": operation,
            "name": self.name or self.object_id,
            "position": self.position.as_dict(),
            "region": self.region,
            "stage": self.stage,
            "priority": int(self.priority),
            "enabled": bool(self.enabled),
            "parameters": copy.deepcopy(self.parameters),
            "source": self.source,
            "editable_by_admin": True,
            "last_output": copy.deepcopy(self.last_output),
        }

    def execute(self, context):
        output = {"object_id": self.object_id, "object_type": self.object_type, "value": 0.0}
        self.last_output = output
        return output


class Sphere(QPYObject):
    """Sphere — centralny stan: integracja informacji Q-BRAIN."""

    def __init__(self, object_id="qbrain_sphere", position=None, **kwargs):
        super().__init__(object_id, "Sphere", position=position or Coordinate4D(), stage="Q-BRAIN CORE", **kwargs)
        self.central_state = {}

    def execute(self, context):
        metrics = context.get("metrics") or {}
        self.central_state = {
            "generation": context.get("generation"),
            "metrics": copy.deepcopy(metrics),
            "recommended_variant": copy.deepcopy((context.get("projection") or {}).get("recommended_variant")),
            "entropy_mode": (context.get("entropy") or {}).get("mode"),
        }
        output = {
            "object_id": self.object_id, "object_type": "Sphere",
            "value": _round(1.0 - float(metrics.get("risk", 0.0))),
            "central_state": copy.deepcopy(self.central_state),
            "control": {"sphere_integration": True},
        }
        self.last_output = output
        return output


class Node(QPYObject):
    """Node — jednostka informacji: sygnał regionu/gatunku/metryki."""

    def __init__(self, object_id, position=None, **kwargs):
        super().__init__(object_id, "Node", position=position or Coordinate4D(), **kwargs)

    def execute(self, context):
        metric = self.parameters.get("metric")
        value = _metric_value(context, metric) if metric else None
        if value is None:
            region_name = self.region or self.parameters.get("region")
            field_name = self.parameters.get("field", "danger")
            for item in (context.get("state") or {}).get("regions", []):
                if item.get("region") == region_name:
                    value = float(item.get(field_name, 0)) / 10.0
                    break
        if value is None:
            value = float(self.parameters.get("value", 0.5))
        gain = float(self.parameters.get("gain", 1.0))
        output = {"object_id": self.object_id, "object_type": "Node", "value": _round(_clamp(float(value) * gain, 0.0, 1.0)), "metric": metric}
        self.last_output = output
        return output


class Link(QPYObject):
    """Link — relacja: przenosi aktywację z wagą i tłumieniem odległości."""

    def __init__(self, object_id, source_id, target_id, weight=1.0, **kwargs):
        super().__init__(object_id, "Link", **kwargs)
        self.source_id = source_id
        self.target_id = target_id
        self.weight = float(weight)

    def as_dict(self):
        data = super().as_dict()
        data.update({"from": self.source_id, "to": self.target_id, "weight": _round(self.weight)})
        return data

    def execute(self, context, activations=None, objects=None):
        activations = activations or {}
        source_value = float(activations.get(self.source_id, 0.0))
        distance = 0.0
        if objects and self.source_id in objects and self.target_id in objects:
            distance = objects[self.source_id].position.spatial_distance(objects[self.target_id].position)
        attenuation = 1.0 / (1.0 + distance / 3000.0)
        value = _round(_clamp(source_value * self.weight * attenuation, 0.0, 1.0))
        output = {
            "object_id": self.object_id, "object_type": "Link", "value": value,
            "from": self.source_id, "to": self.target_id, "weight": _round(self.weight),
            "distance_m": _round(distance, 3), "attenuation": _round(attenuation),
        }
        self.last_output = output
        return output


class Ring(QPYObject):
    """Ring — proces cykliczny: retrospekcja albo prospekcja w zmiennej t."""

    def __init__(self, object_id, ring_kind="retrospective", direction=-1, **kwargs):
        super().__init__(object_id, "Ring", **kwargs)
        self.ring_kind = ring_kind
        self.direction = int(direction)
        self.angle_deg = float(self.parameters.get("phase_deg", 0.0))

    def execute(self, context):
        generation = int(context.get("generation", 0))
        speed = float(self.parameters.get("angular_speed_deg", 30.0))
        self.angle_deg = _round((float(self.parameters.get("phase_deg", 0.0)) + self.direction * speed * generation) % 360.0)
        markers = 0
        if self.ring_kind == "retrospective":
            markers = len(((context.get("retrospection") or {}).get("atto_markers") or []))
        else:
            markers = len((context.get("projection") or {}).get("variants", []))
        output = {
            "object_id": self.object_id, "object_type": "Ring", "value": _round(_clamp(markers / 20.0, 0.0, 1.0)),
            "ring_kind": self.ring_kind, "direction": self.direction, "angle_deg": self.angle_deg, "markers": markers,
        }
        self.last_output = output
        return output


class Vector(QPYObject):
    """Vector — kierunek przepływu aktywacji."""

    def __init__(self, object_id, direction=None, magnitude=1.0, **kwargs):
        super().__init__(object_id, "Vector", **kwargs)
        self.direction = direction or {"x": 1.0, "y": 0.0, "z": 0.0}
        self.magnitude = float(magnitude)

    def execute(self, context, activations=None):
        activations = activations or {}
        source = self.parameters.get("source")
        value = float(activations.get(source, self.parameters.get("value", 0.5))) * self.magnitude
        length = math.sqrt(sum(float(self.direction.get(k, 0.0)) ** 2 for k in ("x", "y", "z"))) or 1.0
        output = {
            "object_id": self.object_id, "object_type": "Vector", "value": _round(_clamp(value, 0.0, 1.0)),
            "direction": {k: _round(float(self.direction.get(k, 0.0)) / length) for k in ("x", "y", "z")},
            "magnitude": _round(self.magnitude),
            "target": self.parameters.get("target"),
        }
        self.last_output = output
        return output


class Gate(QPYObject):
    """Gate — warunek logiczny sterujący przepływem i parametrami predykcji."""

    def __init__(self, object_id, metric="risk", operator="<=", threshold=0.5, **kwargs):
        super().__init__(object_id, "Gate", **kwargs)
        self.parameters.setdefault("metric", metric)
        self.parameters.setdefault("operator", operator)
        self.parameters.setdefault("threshold", threshold)

    def execute(self, context):
        metric = self.parameters.get("metric", "risk")
        operator = self.parameters.get("operator", "<=")
        threshold = self.parameters.get("threshold", 0.5)
        value = _metric_value(context, metric)
        passed = _compare(value, operator, threshold)
        if passed:
            control = {
                "scenario_temperature": float(self.parameters.get("pass_scenario_temperature", 1.0)),
                "uncertainty_modifier": float(self.parameters.get("pass_uncertainty_modifier", 0.0)),
                "risk_penalty": float(self.parameters.get("pass_risk_penalty", 0.0)),
                "action_gate": self.parameters.get("pass_action_gate", "allow_action"),
            }
        else:
            control = {
                "scenario_temperature": float(self.parameters.get("fail_scenario_temperature", 1.25)),
                "uncertainty_modifier": float(self.parameters.get("fail_uncertainty_modifier", 0.04)),
                "risk_penalty": float(self.parameters.get("fail_risk_penalty", 0.15)),
                "action_gate": self.parameters.get("fail_action_gate", "allow_with_caution"),
            }
        output = {
            "object_id": self.object_id, "object_type": "Gate", "value": 1.0 if passed else 0.0,
            "metric": metric, "metric_value": _round(value) if isinstance(value, (int, float)) else value,
            "operator": operator, "threshold": threshold, "passed": bool(passed),
            "control": control,
        }
        self.last_output = output
        return output


class Field(QPYObject):
    """Field — obszar oddziaływania: siła pola zależy od geometrii."""

    def __init__(self, object_id, radius_m=1500.0, effect=None, **kwargs):
        super().__init__(object_id, "Field", **kwargs)
        self.radius_m = float(radius_m)
        self.effect = effect or {}

    def strength_at(self, position):
        distance = self.position.spatial_distance(position)
        return _clamp(1.0 - distance / max(1.0, self.radius_m), 0.0, 1.0)

    def execute(self, context):
        target_region = context.get("region") or self.region or "Krakow"
        target_position = region_position(target_region, context.get("state"), int(context.get("generation", 0)))
        strength = self.strength_at(target_position)
        effect = dict(self.effect or self.parameters.get("effect") or {})
        control = {}
        if strength > 0:
            if "uncertainty_modifier" in effect:
                control["uncertainty_modifier"] = float(effect["uncertainty_modifier"]) * strength
            if "scenario_temperature" in effect:
                control["scenario_temperature"] = float(effect["scenario_temperature"])
            if effect.get("seismic_guard"):
                control["seismic_guard"] = True
            if "risk_penalty" in effect:
                control["risk_penalty"] = float(effect["risk_penalty"]) * strength
        output = {
            "object_id": self.object_id, "object_type": "Field", "value": _round(strength),
            "target_region": target_region, "radius_m": _round(self.radius_m), "effect": effect, "control": control,
        }
        self.last_output = output
        return output


class TimeNode(QPYObject):
    """TimeNode — stan w określonym kroku t."""

    def __init__(self, object_id, t_generation=0, **kwargs):
        super().__init__(object_id, "TimeNode", **kwargs)
        self.t_generation = int(t_generation)
        self.stored_state = None

    def execute(self, context):
        state = context.get("state") or {}
        projection = context.get("projection") or {}
        value = 0.0
        found = None
        for variant in projection.get("variants", []):
            for point in variant.get("points", []):
                if int(point.get("generation", -1)) == self.t_generation:
                    found = {"variant": variant.get("name"), "metrics": copy.deepcopy(point.get("metrics")), "epistemic_status": "prediction"}
                    value = 1.0 - float((point.get("metrics") or {}).get("risk", 0.0))
                    break
        if found is None and int(state.get("generation", 0)) == self.t_generation:
            found = {"metrics": copy.deepcopy(context.get("metrics")), "epistemic_status": "observed_fact"}
            value = 1.0 - float((context.get("metrics") or {}).get("risk", 0.0))
        self.stored_state = found
        output = {
            "object_id": self.object_id, "object_type": "TimeNode", "value": _round(_clamp(value, 0.0, 1.0)),
            "t_generation": self.t_generation, "stored_state": copy.deepcopy(found),
        }
        self.last_output = output
        return output


OBJECT_CLASSES = {
    "Sphere": Sphere, "Node": Node, "Link": Link, "Ring": Ring,
    "Vector": Vector, "Gate": Gate, "Field": Field, "TimeNode": TimeNode,
}


class QPYProgram:
    """Program QPY: graf obiektów-operatorów sterujący cyklem Q-BRAIN."""

    def __init__(self, program_id="qbrain_control", name="Program sterowania Q-BRAIN"):
        self.program_id = program_id
        self.name = name
        self.objects = {}
        self.links = {}

    def add_object(self, obj):
        if isinstance(obj, Link):
            self.links[obj.object_id] = obj
        self.objects[obj.object_id] = obj
        return obj

    def move_object(self, object_id, position):
        obj = self.objects[object_id]
        obj.move(position)
        return obj

    def connect(self, link_id, source_id, target_id, weight=1.0, parameters=None):
        link = Link(link_id, source_id, target_id, weight=weight, parameters=parameters or {})
        return self.add_object(link)

    def set_parameters(self, object_id, parameters, replace=False):
        obj = self.objects[object_id]
        obj.set_parameters(parameters, replace=replace)
        return obj

    def execute(self, context):
        context = dict(context or {})
        activations = {}
        outputs = []
        control = {
            "scenario_temperature": 1.0,
            "uncertainty_modifier": 0.0,
            "risk_penalty": 0.0,
            "action_gate": "allow_action",
            "seismic_guard": False,
            "stage_modifiers": {},
        }
        stage_outputs = {stage: [] for stage in QPY_STAGE_ORDER}
        ordered = sorted(
            [o for o in self.objects.values() if o.enabled and not isinstance(o, Link)],
            key=lambda o: (QPY_STAGE_ORDER.index(o.stage) if o.stage in QPY_STAGE_ORDER else 99, -o.priority, o.object_id),
        )
        for obj in ordered:
            if isinstance(obj, Vector):
                output = obj.execute(context, activations=activations)
            else:
                output = obj.execute(context)
            activations[obj.object_id] = float(output.get("value", 0.0))
            outputs.append(output)
            stage_outputs.setdefault(obj.stage, []).append(output)
            obj_control = output.get("control") or {}
            if "scenario_temperature" in obj_control:
                control["scenario_temperature"] *= float(obj_control["scenario_temperature"])
            if "uncertainty_modifier" in obj_control:
                control["uncertainty_modifier"] += float(obj_control["uncertainty_modifier"])
            if "risk_penalty" in obj_control:
                control["risk_penalty"] += float(obj_control["risk_penalty"])
            if obj_control.get("seismic_guard"):
                control["seismic_guard"] = True
            gate = obj_control.get("action_gate")
            if gate == "block_action":
                control["action_gate"] = "block_action"
            elif gate == "allow_with_caution" and control["action_gate"] != "block_action":
                control["action_gate"] = "allow_with_caution"
            control["stage_modifiers"].setdefault(obj.stage, []).append({
                "object_id": obj.object_id, "object_type": obj.object_type, "control": copy.deepcopy(obj_control),
            })
        for link in sorted(self.links.values(), key=lambda item: item.object_id):
            output = link.execute(context, activations=activations, objects=self.objects)
            activations[link.target_id] = _round(_clamp(activations.get(link.target_id, 0.0) + float(output.get("value", 0.0)), 0.0, 1.0))
            outputs.append(output)
        control["scenario_temperature"] = _round(_clamp(control["scenario_temperature"], 0.35, 2.5))
        control["uncertainty_modifier"] = _round(_clamp(control["uncertainty_modifier"], -0.2, 0.3))
        control["risk_penalty"] = _round(_clamp(control["risk_penalty"], 0.0, 1.0))
        return {
            "ok": True,
            "program_id": self.program_id,
            "name": self.name,
            "principle": "geometria = program: układ i parametry obiektów QPY sterują cyklem Q-BRAIN bez zmiany kodu",
            "stage_order": QPY_STAGE_ORDER,
            "objects": [o.as_dict() for o in self.objects.values()],
            "links": [link.as_dict() for link in self.links.values()],
            "outputs": outputs,
            "stage_outputs": stage_outputs,
            "activations": activations,
            "control": control,
            "object_table": copy.deepcopy(QPY_OBJECT_TABLE),
            "game_scale": game_scale(),
        }


def build_qpy_control_program(state):
    """Domyślny program QPY sterujący predykcją i cyklem Q-BRAIN."""
    ensure_qbrain_state(state)
    generation = int(state.get("generation", 0))
    program = QPYProgram()
    sphere_pos = neon_house_position(generation, state.get("updated_at"))
    program.add_object(Sphere("qbrain_sphere", position=sphere_pos, name="Kula Q-BRAIN", priority=100))
    program.add_object(Node(
        "input_world_node", position=region_position("Krakow", state, generation),
        name="Wejście: ryzyko świata", region="Krakow", stage="WEJŚCIE INFORMACYJNE",
        parameters={"metric": "risk", "gain": 1.0}, priority=80))
    program.add_object(Ring(
        "ring_a", ring_kind="retrospective", direction=-1, name="Pierścień A",
        stage="RETROSPEKCJA", parameters={"phase_deg": 0.0}, priority=70))
    program.add_object(Ring(
        "ring_b", ring_kind="prospective", direction=1, name="Pierścień B",
        stage="PROSPEKCJA", parameters={"phase_deg": 90.0}, priority=70))
    program.add_object(Gate(
        "prediction_risk_gate", metric="risk", operator="<=", threshold=0.5,
        name="Bramka ryzyka predykcji", stage="PROSPEKCJA", priority=90,
        parameters={
            "metric": "risk", "operator": "<=", "threshold": 0.5,
            "pass_scenario_temperature": 1.0, "pass_uncertainty_modifier": 0.0, "pass_risk_penalty": 0.0,
            "fail_scenario_temperature": 1.25, "fail_uncertainty_modifier": 0.04, "fail_risk_penalty": 0.15,
            "qpy_control": True,
        }))
    program.add_object(Field(
        "seismic_guard_field", position=region_position("BielskoBiala", state, generation),
        radius_m=1500.0, name="Pole ochronne Bielsko-Biała", region="BielskoBiala",
        stage="SELF-CRITICAL ENGINE", priority=95,
        effect={"seismic_guard": True, "uncertainty_modifier": -0.01},
        parameters={"effect": {"seismic_guard": True, "uncertainty_modifier": -0.01}, "qpy_control": True}))
    program.add_object(TimeNode(
        "future_time_node", t_generation=generation + 5, name="Stan t+5",
        stage="PROSPEKCJA", priority=60, parameters={"qpy_control": True}))
    program.add_object(Vector(
        "input_to_sphere_vector", direction={"x": 1.0, "y": 0.4, "z": 0.1}, magnitude=0.9,
        name="Wektor wejście -> kula", stage="Q-BRAIN CORE", priority=75,
        parameters={"source": "input_world_node", "target": "qbrain_sphere"}))
    program.connect("link_input_sphere", "input_world_node", "qbrain_sphere", weight=0.9)
    program.connect("link_sphere_gate", "qbrain_sphere", "prediction_risk_gate", weight=0.8)
    program.connect("link_gate_future", "prediction_risk_gate", "future_time_node", weight=0.7)
    return program


def _object_from_qpy_node(state, node):
    params = copy.deepcopy(node.get("parameters") or {})
    qpy_meta = node.get("qpy_object") if isinstance(node.get("qpy_object"), dict) else {}
    object_type = (
        params.get("qpy_object_type") or qpy_meta.get("object_type")
        or _LEGACY_TO_OBJECT.get(str(node.get("type") or "node").lower(), "Node"))
    if object_type not in QPY_OBJECT_TYPES:
        object_type = "Node"
    generation = int(state.get("generation", 0))
    position = _position_dict(node.get("position"), generation=generation)
    common = {
        "name": node.get("name") or node.get("id"),
        "region": node.get("region"),
        "stage": params.get("stage") or qpy_meta.get("stage") or "Q-BRAIN CORE",
        "priority": int(node.get("priority", 50)),
        "enabled": bool(node.get("enabled", True)),
        "parameters": params,
        "source": f"qpy_spatial:{node.get('program_id')}",
    }
    object_id = str(node.get("id"))
    if object_type == "Sphere":
        return Sphere(object_id, position=position, **common)
    if object_type == "Gate":
        return Gate(object_id, position=position, **common)
    if object_type == "Field":
        return Field(object_id, position=position, radius_m=float(node.get("field_radius_m", params.get("radius_m", 1500.0))), effect=params.get("effect") or {}, **common)
    if object_type == "Ring":
        return Ring(object_id, position=position, ring_kind=params.get("ring_kind", "retrospective"), direction=int(params.get("direction", -1)), **common)
    if object_type == "Vector":
        return Vector(object_id, position=position, direction=params.get("direction") or {"x": 1.0, "y": 0.0, "z": 0.0}, magnitude=float(params.get("magnitude", 1.0)), **common)
    if object_type == "TimeNode":
        return TimeNode(object_id, position=position, t_generation=int(params.get("t_generation", generation)), **common)
    if object_type == "Link":
        return Link(object_id, params.get("from") or params.get("source") or "qbrain_sphere", params.get("to") or params.get("target") or "qbrain_sphere", weight=float(params.get("weight", 1.0)), position=position, **common)
    return Node(object_id, position=position, **common)


def program_from_qpy_state(state):
    """Buduje program sterowania z domyślnego grafu + edycji admina w QPY SPATIAL."""
    program = build_qpy_control_program(state)
    qpy = state.get("qpy_spatial") if isinstance(state.get("qpy_spatial"), dict) else {}
    for node in qpy.get("nodes", []):
        if not isinstance(node, dict):
            continue
        params = node.get("parameters") if isinstance(node.get("parameters"), dict) else {}
        is_control = (
            node.get("program_id") == "qbrain_control"
            or params.get("qpy_control") is True
            or bool(params.get("qpy_object_type"))
            or isinstance(node.get("qpy_object"), dict)
        )
        if is_control:
            program.add_object(_object_from_qpy_node(state, node))
    for edge in qpy.get("edges", []):
        if not isinstance(edge, dict):
            continue
        params = edge.get("parameters") if isinstance(edge.get("parameters"), dict) else {}
        if edge.get("program_id") == "qbrain_control" or params.get("qpy_control") is True:
            program.connect(
                str(edge.get("id")), str(edge.get("from")), str(edge.get("to")),
                weight=float(edge.get("weight", 1.0)), parameters=params)
    return program


def qpy_control_context(state, projection=None, forecast=None, retrospection=None,
                        input_signals=None, entropy=None, region=None):
    """Wykonuje program QPY i zwraca parametry sterujące cyklem/predykcją."""
    ensure_qbrain_state(state)
    metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
    if entropy is None:
        try:
            from ..core.entropy import entropy_prediction_context

            entropy = entropy_prediction_context(state, projection=projection, forecast=forecast)
        except Exception:
            entropy = {}
    context = {
        "state": state,
        "generation": int(state.get("generation", 0)),
        "metrics": metrics,
        "projection": projection,
        "forecast": forecast,
        "retrospection": retrospection,
        "input_signals": input_signals or {},
        "entropy": entropy,
        "region": region or ((input_signals or {}).get("region") if isinstance(input_signals, dict) else None) or "Krakow",
    }
    program = program_from_qpy_state(state)
    result = program.execute(context)
    result["context_metrics"] = metrics
    result["input_signals"] = copy.deepcopy(input_signals or {})
    return result


def qpy_control_summary(state, projection=None, forecast=None, retrospection=None, input_signals=None, entropy=None):
    result = qpy_control_context(
        state, projection=projection, forecast=forecast, retrospection=retrospection,
        input_signals=input_signals, entropy=entropy)
    return {
        "program_id": result["program_id"],
        "object_count": len(result["objects"]),
        "link_count": len(result["links"]),
        "control": result["control"],
        "gate_outputs": [o for o in result["outputs"] if o.get("object_type") == "Gate"],
        "principle": result["principle"],
    }


__all__ = [
    "QPY_OBJECT_TABLE", "QPY_OBJECT_TYPES", "QPY_STAGE_ORDER",
    "QPYObject", "Sphere", "Node", "Link", "Ring", "Vector", "Gate", "Field", "TimeNode",
    "OBJECT_CLASSES", "QPYProgram", "build_qpy_control_program",
    "program_from_qpy_state", "qpy_control_context", "qpy_control_summary",
]
