#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
QPY SPATIAL — programowanie przestrzenne NEON-a.

QPY SPATIAL jest koncepcją programowania przestrzennego, w którym algorytmy
i polecenia są rozmieszczane geometrycznie, zamiast występować wyłącznie
jako liniowy tekst.

Ten moduł implementuje program NEON-a jako graf przestrzenny:

- węzły poleceń mają pozycje 3D w świecie 7,5 x 7,5 km, regiony,
  pola wpływu i okna czasu Q-BRAIN 4D;
- krawędzie przenoszą dane, decyzje, wyzwolenia i trasy migracji;
- silnik wykonuje program przez geometrię: pola, odległości, przecięcia,
  korytarze ścieżek i propagację sygnałów;
- konflikty pól są wykrywane i rozstrzygane z samokrytycyzmem NEON-a.

Współrzędne API są w metrach. Osie są zgodne z UE5: +X = północ,
+Y = wschód, +Z = góra. UE5 przelicza metry na centymetry.
"""

from __future__ import annotations

import copy
import math
import re
from datetime import datetime

QPY_VERSION = 1
WORLD_HALF_SIZE_M = 3750.0
REGION_SIZE_M = 1500.0
REGION_HALF_SIZE_M = REGION_SIZE_M / 2.0

# Środki regionów w metrach — zgodne z UWorldMapSubsystem (cm / 100).
REGION_CENTERS_M = {
    "BielskoBiala": {"x": -3000.0, "y": 0.0, "z": 0.0},
    "Krakow": {"x": -1500.0, "y": 1500.0, "z": 0.0},
    "Wroclaw": {"x": 0.0, "y": -1500.0, "z": 0.0},
    "Warszawa": {"x": 1500.0, "y": 1500.0, "z": 0.0},
    "Gdansk": {"x": 3000.0, "y": 0.0, "z": 0.0},
    "Poznan": {"x": 1500.0, "y": -1500.0, "z": 0.0},
    "Lodz": {"x": 0.0, "y": 0.0, "z": 0.0},
    "Szczecin": {"x": 3000.0, "y": -3000.0, "z": 0.0},
    "Lublin": {"x": 0.0, "y": 3000.0, "z": 0.0},
    "Katowice": {"x": -1500.0, "y": 0.0, "z": 0.0},
    "Bialystok": {"x": 3000.0, "y": 3000.0, "z": 0.0},
    "Rzeszow": {"x": -1500.0, "y": 3000.0, "z": 0.0},
    "Torun": {"x": 1500.0, "y": 0.0, "z": 0.0},
    "Bydgoszcz": {"x": 3000.0, "y": -1500.0, "z": 0.0},
    "Opole": {"x": -1500.0, "y": -1500.0, "z": 0.0},
    "Kielce": {"x": 0.0, "y": 1500.0, "z": 0.0},
    "Olsztyn": {"x": 3000.0, "y": 1500.0, "z": 0.0},
    "GorzowWielkopolski": {"x": 1500.0, "y": -3000.0, "z": 0.0},
    "ZielonaGora": {"x": 0.0, "y": -3000.0, "z": 0.0},
}

# Dom NEON-a: Bielsko-Biała + offset POI NeonHouse_Bielsko (450 m, 600 m).
NEON_HOUSE_POSITION_M = {"x": -2550.0, "y": 600.0, "z": 120.0}

ALWAYS_SEISMIC_SAFE = {"BielskoBiala", "Wroclaw"}

NODE_TYPES = {
    "sensor",
    "rule",
    "action",
    "path",
    "gate",
    "memory",
    "forecast",
    "quest",
    "field",
}

DOMAINS = {
    "seismic",
    "migration",
    "fate",
    "weather",
    "evolution",
    "portal",
    "qbrain",
    "admin",
    "generic",
}

EDGE_TYPES = {
    "data_flow",
    "decision_flow",
    "path",
    "inhibits",
    "amplifies",
    "triggers",
    "requires",
}

FIELD_SHAPES = {"sphere", "cylinder", "box", "path_corridor"}

# QPY SPATIAL jako język sterowania Q-BRAIN: obiekt przestrzenny jest
# jednocześnie strukturą danych i operatorem obliczeniowym.
QPY_OBJECT_TABLE = [
    {"object_type": "Sphere", "role_pl": "Centralny stan"},
    {"object_type": "Node", "role_pl": "Jednostka informacji"},
    {"object_type": "Link", "role_pl": "Relacja"},
    {"object_type": "Ring", "role_pl": "Proces cykliczny"},
    {"object_type": "Vector", "role_pl": "Kierunek przepływu"},
    {"object_type": "Gate", "role_pl": "Warunek logiczny"},
    {"object_type": "Field", "role_pl": "Obszar oddziaływania"},
    {"object_type": "TimeNode", "role_pl": "Stan w określonym kroku"},
]
QPY_OBJECT_TYPES = {item["object_type"] for item in QPY_OBJECT_TABLE}
QPY_OBJECT_ROLES = {item["object_type"]: item["role_pl"] for item in QPY_OBJECT_TABLE}
QPY_OBJECT_TO_NODE_TYPE = {
    "Sphere": "field",
    "Node": "sensor",
    "Ring": "rule",
    "Vector": "path",
    "Gate": "gate",
    "Field": "field",
    "TimeNode": "forecast",
}
QPY_OBJECT_TO_EDGE_TYPE = {"Link": "decision_flow", "Vector": "path"}
QPY_CONTROL_STAGES = [
    "WEJŚCIE INFORMACYJNE", "Q-BRAIN CORE", "RETROSPEKCJA", "PROSPEKCJA",
    "SELF-CRITICAL ENGINE", "WYNIK / DZIAŁANIE",
]

EXECUTION_LOG_MAX = 100
CONFLICT_HISTORY_MAX = 100


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(float(value))


def _as_float(value, default=0.0):
    return float(value) if _is_number(value) else float(default)


def _as_int(value, default=0):
    return int(value) if _is_number(value) else int(default)


def _clean_id(raw, fallback):
    text = re.sub(r"[^A-Za-z0-9_.-]+", "_", str(raw or "").strip())
    return text or fallback


def _position(raw, default=None):
    default = default or {"x": 0.0, "y": 0.0, "z": 0.0}
    if not isinstance(raw, dict):
        return dict(default)
    # Akceptuj x/y/z oraz x_m/y_m/z_m z klientów UE5.
    return {
        "x": _as_float(raw.get("x", raw.get("x_m")), default.get("x", 0.0)),
        "y": _as_float(raw.get("y", raw.get("y_m")), default.get("y", 0.0)),
        "z": _as_float(raw.get("z", raw.get("z_m")), default.get("z", 0.0)),
    }


def _offset_position(base, dx=0.0, dy=0.0, dz=0.0):
    return {"x": base["x"] + dx, "y": base["y"] + dy, "z": base["z"] + dz}


def _distance_2d(a, b):
    return math.hypot(a["x"] - b["x"], a["y"] - b["y"])


def _distance_3d(a, b):
    return math.sqrt((a["x"] - b["x"]) ** 2 + (a["y"] - b["y"]) ** 2 + (a["z"] - b["z"]) ** 2)


def _point_segment_distance_2d(point, start, end):
    px, py = point["x"], point["y"]
    ax, ay = start["x"], start["y"]
    bx, by = end["x"], end["y"]
    dx, dy = bx - ax, by - ay
    length_sq = dx * dx + dy * dy
    if length_sq <= 0:
        return _distance_2d(point, start)
    t = _clamp(((px - ax) * dx + (py - ay) * dy) / length_sq, 0.0, 1.0)
    closest = {"x": ax + t * dx, "y": ay + t * dy, "z": point.get("z", 0.0)}
    return _distance_2d(point, closest)


def _polyline_distance_2d(point, waypoints):
    if not waypoints:
        return float("inf")
    if len(waypoints) == 1:
        return _distance_2d(point, waypoints[0])
    return min(
        _point_segment_distance_2d(point, waypoints[i], waypoints[i + 1])
        for i in range(len(waypoints) - 1)
    )


def region_at_position(position):
    """Region punktu: kwadrat regionu albo najbliższy środek (dzicz buforowa)."""
    pos = _position(position)
    for region, center in REGION_CENTERS_M.items():
        if (
            abs(pos["x"] - center["x"]) <= REGION_HALF_SIZE_M
            and abs(pos["y"] - center["y"]) <= REGION_HALF_SIZE_M
        ):
            return region
    return min(REGION_CENTERS_M, key=lambda name: _distance_2d(pos, REGION_CENTERS_M[name]))


def _region_state(state, region):
    for item in state.get("regions", []):
        if isinstance(item, dict) and item.get("region") == region:
            return item
    return {"region": region, "neon_level": 0, "magic_level": 0, "danger": 0,
            "vegetation": 0, "seismic_activity": 0}


def _seismic_activity(state, region):
    return _as_int(_region_state(state, region).get("seismic_activity"), 0)


def _parse_timestamp(raw):
    if not isinstance(raw, str) or not raw.strip():
        return None
    text = raw.strip().replace("Z", "+00:00")
    try:
        return datetime.fromisoformat(text)
    except ValueError:
        return None


def qbrain_time_context(state, payload=None):
    """Kontekst czasu Q-BRAIN 4D dla QPY.

    Czas jest zmienną obliczeniową modelu: pokolenie, rzeczywisty czas,
    historia i projekcje. Jeżeli rdzeń ma zapisany stan Q-BRAIN, QPY
    wykorzystuje jego prognozy/projekcje; w przeciwnym razie buduje
    zgodny lokalny kontekst z bieżącego stanu NEON-a.
    """
    payload = payload if isinstance(payload, dict) else {}
    supplied_time = payload.get("time") if isinstance(payload.get("time"), dict) else {}
    timestamp = (
        supplied_time.get("timestamp")
        or payload.get("timestamp")
        or _now_iso()
    )
    parsed = _parse_timestamp(timestamp) or datetime.now().astimezone()
    generation = _as_int(
        supplied_time.get("generation", payload.get("generation")),
        _as_int(state.get("generation"), 0),
    )
    horizon = _as_int(
        supplied_time.get(
            "projection_horizon_generations",
            payload.get("projection_horizon_generations"),
        ),
        5,
    )
    horizon = int(_clamp(horizon, 0, 25))

    qbrain_state = None
    for key in ("qbrain4d", "qbrain", "q_brain_4d"):
        if isinstance(state.get(key), dict):
            qbrain_state = state[key]
            break

    forecast = {}
    projection = None
    supplied_forecast = payload.get("_qbrain_forecast") or payload.get("qbrain_forecast")
    supplied_projection = payload.get("_qbrain_projection") or payload.get("qbrain_projection")
    if isinstance(supplied_forecast, dict):
        forecast = copy.deepcopy(supplied_forecast)
    if isinstance(supplied_projection, dict):
        projection = copy.deepcopy(supplied_projection)
    if qbrain_state:
        if not forecast and isinstance(qbrain_state.get("last_forecast"), dict):
            forecast = copy.deepcopy(qbrain_state["last_forecast"])
        elif not forecast and isinstance(qbrain_state.get("forecast"), dict):
            forecast = copy.deepcopy(qbrain_state["forecast"])
        if projection is None and isinstance(qbrain_state.get("last_projection"), dict):
            projection = copy.deepcopy(qbrain_state["last_projection"])
        elif projection is None and isinstance(qbrain_state.get("projection"), dict):
            projection = copy.deepcopy(qbrain_state["projection"])
        elif projection is None and isinstance(qbrain_state.get("projections"), list) and qbrain_state["projections"]:
            projection = copy.deepcopy(qbrain_state["projections"][-1])

    # Lokalna prognoza zgodna z Q-BRAIN: ryzyko sejsmiczne i trendy regionów.
    seismic_risk = {}
    region_trends = {}
    for region in REGION_CENTERS_M:
        item = _region_state(state, region)
        activity = _as_int(item.get("seismic_activity"), 0)
        if region in ALWAYS_SEISMIC_SAFE:
            activity = 0
        seismic_risk[region] = round(_clamp(activity / 10.0, 0.0, 1.0), 4) if activity > 0 else 0.0
        region_trends[region] = {
            "neon_level": _as_int(item.get("neon_level"), 0),
            "magic_level": _as_int(item.get("magic_level"), 0),
            "danger": _as_int(item.get("danger"), 0),
            "vegetation": _as_int(item.get("vegetation"), 0),
            "seismic_activity": activity,
        }

    # Normalizacja rzeczywistej prognozy qbrain4d.forecast():
    # regions jest listą z probability_any_quake, weather ma probabilities,
    # a migracje są w species_migrations.
    if forecast:
        normalized_risk = dict(seismic_risk)
        forecast_regions = forecast.get("regions")
        if isinstance(forecast_regions, list):
            for item in forecast_regions:
                if not isinstance(item, dict):
                    continue
                region_name = item.get("region")
                seismic = item.get("seismic") if isinstance(item.get("seismic"), dict) else {}
                if region_name in normalized_risk:
                    normalized_risk[region_name] = round(
                        _clamp(_as_float(seismic.get("probability_any_quake"), normalized_risk[region_name]), 0.0, 1.0), 4
                    )
                    projected = item.get("projected") if isinstance(item.get("projected"), dict) else {}
                    if projected:
                        region_trends[region_name].update({
                            key: _as_int(projected.get(key), region_trends[region_name].get(key, 0))
                            for key in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")
                        })
        forecast = dict(forecast)
        forecast["seismic_risk"] = normalized_risk
        forecast.setdefault("regions_by_name", region_trends)
        forecast.setdefault("source", "qbrain4d")
    else:
        forecast = {
            "seismic_risk": seismic_risk,
            "regions": region_trends,
            "source": "qpy_local_qbrain_compatible",
        }

    return {
        "model": "Q-BRAIN 4D",
        "time_is_computational_variable": True,
        "generation": generation,
        "timestamp": parsed.isoformat(timespec="seconds"),
        "hour": round(parsed.hour + parsed.minute / 60.0 + parsed.second / 3600.0, 4),
        "is_night": parsed.hour < 6 or parsed.hour >= 20,
        "projection_horizon_generations": horizon,
        "forecast": forecast,
        "projection": projection,
        "event": copy.deepcopy(state.get("event")),
    }


def _node(
    node_id,
    program_id,
    name,
    node_type,
    domain,
    position,
    region,
    radius,
    priority,
    parameters=None,
    condition=None,
    field_shape="cylinder",
    time_window=None,
    source="NEON",
):
    return {
        "id": node_id,
        "program_id": program_id,
        "name": name,
        "type": node_type,
        "domain": domain,
        "position": _position(position),
        "region": region,
        "field_radius_m": float(radius),
        "field_shape": field_shape,
        "priority": int(priority),
        "enabled": True,
        "parameters": parameters or {},
        "condition": condition or {},
        "time_window": time_window or {
            "generation_from": 0,
            "generation_to": None,
            "hour_from": None,
            "hour_to": None,
            "projection_horizon_generations": 5,
        },
        "qbrain": {
            "time_coordinate": "t",
            "projection_horizon_generations": 5,
            "uncertainty": 0.15,
        },
        "source": source,
        "created_at": _now_iso(),
        "updated_at": _now_iso(),
    }


def _edge(edge_id, program_id, source, target, edge_type, weight=1.0, waypoints=None, parameters=None):
    return {
        "id": edge_id,
        "program_id": program_id,
        "from": source,
        "to": target,
        "type": edge_type,
        "weight": float(weight),
        "geometry": {
            "waypoints": [_position(p) for p in (waypoints or [])],
            "corridor_radius_m": 180.0,
        },
        "parameters": parameters or {},
        "created_at": _now_iso(),
        "updated_at": _now_iso(),
    }


def _normalize_object_type(raw):
    text = str(raw or "").strip()
    aliases = {
        "sphere": "Sphere", "node": "Node", "link": "Link", "ring": "Ring",
        "vector": "Vector", "gate": "Gate", "field": "Field",
        "timenode": "TimeNode", "time_node": "TimeNode", "time node": "TimeNode",
    }
    if text in QPY_OBJECT_TYPES:
        return text
    return aliases.get(text.lower())


def _object_type_from_payload(payload):
    if not isinstance(payload, dict):
        return None
    parameters = payload.get("parameters") if isinstance(payload.get("parameters"), dict) else {}
    for raw in (
        payload.get("object_type"), payload.get("qpy_object_type"),
        payload.get("type"), parameters.get("qpy_object_type"),
        parameters.get("object_type"),
    ):
        object_type = _normalize_object_type(raw)
        if object_type:
            return object_type
    qpy_object = payload.get("qpy_object")
    if isinstance(qpy_object, dict):
        return _normalize_object_type(qpy_object.get("object_type"))
    return None


def _qpy_object_metadata(object_type, payload=None, stage=None):
    if not object_type:
        return None
    payload = payload if isinstance(payload, dict) else {}
    parameters = payload.get("parameters") if isinstance(payload.get("parameters"), dict) else {}
    return {
        "object_type": object_type,
        "role_pl": QPY_OBJECT_ROLES.get(object_type),
        "stage": stage or parameters.get("stage") or payload.get("stage") or "PROSPEKCJA",
        "operator": True,
        "data_and_operator": True,
        "principle": "geometria = program; obiekt przechowuje dane i wykonuje operację obliczeniową",
        "editable_by_admin": True,
    }


def _qpy_control_view(state, projection=None, forecast=None, input_signals=None):
    """Wykonanie programu sterującego Q-BRAIN z pakietu Q_BRAIN_4D (leniwe)."""
    try:
        from Q_BRAIN_4D.geometry.qpy_control import qpy_control_context

        result = qpy_control_context(
            state, projection=projection, forecast=forecast, input_signals=input_signals)
        return {
            "ok": True,
            "program_id": result.get("program_id"),
            "object_table": copy.deepcopy(QPY_OBJECT_TABLE),
            "objects": result.get("objects") or [],
            "links": result.get("links") or [],
            "outputs": result.get("outputs") or [],
            "stage_outputs": result.get("stage_outputs") or {},
            "control": result.get("control"),
            "principle": result.get("principle"),
            "stages": list(QPY_CONTROL_STAGES),
        }
    except Exception as exc:  # pragma: no cover - pakiet jest częścią rdzenia
        return {"ok": False, "error": str(exc), "object_table": copy.deepcopy(QPY_OBJECT_TABLE)}


def _self_critical_qpy_edit(state, edit_summary, conflicts, actor="Marcus"):
    """Edycja QPY przechodzi SCI i trafia do księgi odpowiedzialności."""
    conflicts = conflicts or []
    errors = [c for c in conflicts if c.get("severity") == "error"]
    warnings = [c for c in conflicts if c.get("severity") == "warning"]
    sci_result = None
    sci_claim_id = None
    verdict = None
    try:
        import sci as _sci

        sci_result = _sci.run_sci_cycle(
            state,
            payload={
                "text": f"Edycja QPY SPATIAL ({edit_summary.get('operation')}: {edit_summary.get('id')}) jest zgodna z regułami świata i językiem sterowania Q-BRAIN.",
                "kind": "generic",
                "subject": {"type": "qpy_edit", "id": edit_summary.get("id")},
                "predicate": "qpy_edit_consistent_with_world_rules",
                "parameters": {
                    "edit": copy.deepcopy(edit_summary),
                    "conflict_errors": len(errors),
                    "conflict_warnings": len(warnings),
                },
                "source": "qpy_admin_edit",
                "confidence": 0.55,
            },
        )
        if isinstance(sci_result, dict) and sci_result.get("ok"):
            sci_claim_id = (sci_result.get("claim") or {}).get("id")
            verification = sci_result.get("verification") or {}
            verdict = verification.get("verdict") or (verification.get("verification") or {}).get("verdict")
    except Exception as exc:  # pragma: no cover
        sci_result = {"ok": False, "error": str(exc)}
    if errors or verdict == "refuted":
        action_gate = "block_action"
    elif warnings or verdict in ("inconclusive", "partially_supported", None):
        action_gate = "allow_with_caution"
    else:
        action_gate = "allow_action"
    decision = None
    try:
        import responsibility as _responsibility

        decision = _responsibility.register_decision(
            state,
            "admin_command",
            f"Edycja QPY SPATIAL: {edit_summary.get('operation')} {edit_summary.get('id')}",
            description="Admin Marcus zmienił geometrię programu QPY; zmiana przeszła samokrytykę SCI i wykrywanie konfliktów.",
            source="admin_command",
            actor=actor or "Marcus",
            premises={
                "qpy_edit": copy.deepcopy(edit_summary),
                "sci_claim_id": sci_claim_id,
                "sci_verdict": verdict,
                "conflicts": copy.deepcopy(conflicts),
                "conflict_counts": {"errors": len(errors), "warnings": len(warnings), "total": len(conflicts)},
                "qpy_control": _qpy_control_view(state),
                "action_gate": action_gate,
                "data_refs": ["qpy_spatial program", "SCI generic claim", "Q-BRAIN QPY control"],
            },
            expected_effects=[{"metric": "generation", "expected_delta": 1, "tolerance": 1.5}],
            horizon_generations=1,
        )
    except Exception:
        decision = None
    return {
        "ok": True,
        "sci_claim_id": sci_claim_id,
        "sci_verdict": verdict,
        "sci_result": sci_result,
        "conflict_counts": {"errors": len(errors), "warnings": len(warnings), "total": len(conflicts)},
        "action_gate": action_gate,
        "responsibility_decision": decision,
        "responsibility_decision_id": (decision or {}).get("id"),
        "principle": "Konflikty obiektów QPY są samokrytyką NEON-a; błędy blokują działanie, ostrzeżenia wymagają ostrożności.",
    }


def build_default_qpy_state(state):
    """Buduje startowe programy przestrzenne NEON-a."""
    programs = [
        {
            "id": "seismic_program",
            "name": "Program sejsmiczny NEON-a",
            "domain": "seismic",
            "description": "Pola sejsmiczne tylko nad regionami sejsmicznymi; pola ochronne nad regionami bezpiecznymi.",
            "version": 1,
            "enabled": True,
        },
        {
            "id": "migration_program",
            "name": "Program migracji stworzeń",
            "domain": "migration",
            "description": "Ścieżki geometryczne wilków i kruków oraz pola terytoriów stworzeń.",
            "version": 1,
            "enabled": True,
        },
        {
            "id": "fate_program",
            "name": "Program losu przy Domu NEON-a",
            "domain": "fate",
            "description": "Struktura węzłów: czyny graczy -> ścieżki losu -> zadania NEON-a.",
            "version": 1,
            "enabled": True,
        },
        {
            "id": "weather_program",
            "name": "Program pogody Meta Universum",
            "domain": "weather",
            "description": "Pola pogodowe regionów zasilane prognozą Q-BRAIN 4D.",
            "version": 1,
            "enabled": True,
        },
        {
            "id": "qbrain_time_program",
            "name": "Program czasu Q-BRAIN 4D",
            "domain": "qbrain",
            "description": "Oś czasu, projekcje i decyzje NEON-a jako węzły przy Domu NEON-a.",
            "version": 1,
            "enabled": True,
        },
    ]

    nodes = []
    edges = []

    # --- Program sejsmiczny -------------------------------------------------
    seismic_regions = [
        region for region in REGION_CENTERS_M
        if _seismic_activity(state, region) > 0 and region not in ALWAYS_SEISMIC_SAFE
    ]
    # Stan startowy etapu 4, gdyby starszy stan nie miał jeszcze sejsmiki.
    if not seismic_regions:
        seismic_regions = ["Krakow", "Warszawa", "Gdansk", "Katowice", "Rzeszow"]

    for region in seismic_regions:
        center = REGION_CENTERS_M[region]
        activity = _seismic_activity(state, region)
        sensor_id = f"seismic_sensor_{region.lower()}"
        field_id = f"seismic_field_{region.lower()}"
        nodes.append(_node(
            sensor_id,
            "seismic_program",
            f"Sensor sejsmiczny — {region}",
            "sensor",
            "seismic",
            _offset_position(center, 0, 0, 180),
            region,
            750,
            70,
            parameters={
                "command": {
                    "system": "SeismicSubsystem",
                    "action": "ObserveSeismicRisk",
                    "region": region,
                },
                "seismic_activity": activity,
                "risk_formula": "activity/10 * field_strength * qbrain_forecast",
            },
            condition={"seismic_activity_gt": 0},
        ))
        nodes.append(_node(
            field_id,
            "seismic_program",
            f"Pole sejsmiczne — {region}",
            "field",
            "seismic",
            _offset_position(center, 0, 0, 60),
            region,
            750,
            80,
            parameters={
                "command": {
                    "system": "SeismicSubsystem",
                    "action": "ApplySeismicRiskModifier",
                    "region": region,
                    "destructive": True,
                },
                "risk_modifier": round(0.75 + activity * 0.08, 3),
                "strong_quake_min_activity": 5,
                "damage_only_in_region": True,
            },
            condition={"seismic_activity_gt": 0},
        ))
        edges.append(_edge(
            f"edge_{sensor_id}_to_field",
            "seismic_program",
            sensor_id,
            field_id,
            "decision_flow",
            1.0,
            [_offset_position(center, 0, 0, 180), _offset_position(center, 0, 0, 60)],
        ))

    for region in sorted(ALWAYS_SEISMIC_SAFE):
        center = REGION_CENTERS_M[region]
        guard_id = f"seismic_guard_{region.lower()}"
        nodes.append(_node(
            guard_id,
            "seismic_program",
            f"Pole ochronne — {region}",
            "gate",
            "seismic",
            _offset_position(center, 0, 0, 140),
            region,
            750,
            100,
            parameters={
                "command": {
                    "system": "SeismicSubsystem",
                    "action": "ForbidSeismicDestruction",
                    "region": region,
                    "destructive": False,
                },
                "safety_rule": "always_seismic_safe",
                "risk_modifier": 0.0,
            },
            condition={"always_safe": True},
        ))

    nodes.append(_node(
        "seismic_strong_quake_gate",
        "seismic_program",
        "Bramka silnych wstrząsów",
        "gate",
        "seismic",
        _offset_position(NEON_HOUSE_POSITION_M, -120, -80, 80),
        "BielskoBiala",
        900,
        95,
        parameters={
            "command": {
                "system": "SeismicSubsystem",
                "action": "GateStrongEarthquakes",
            },
            "strong_magnitude_threshold": 6.0,
            "strong_min_activity": 5,
            "strong_cooldown_days": 3,
            "strong_roll_chance": 0.25,
        },
        condition={"qbrain_projection_required": True},
    ))
    nodes.append(_node(
        "seismic_rescue_quest_gate",
        "seismic_program",
        "Bramka zadań ratunkowych",
        "quest",
        "seismic",
        _offset_position(NEON_HOUSE_POSITION_M, 120, -80, 80),
        "BielskoBiala",
        900,
        90,
        parameters={
            "command": {
                "system": "QuestComponent",
                "action": "OfferQuest",
                "quest_id": "Seismic_RescueSurvivors",
            },
            "min_magnitude": 5.0,
            "rescue_deed": "RescuedFromRubble",
            "loot_deed": "LootedRuins",
        },
        condition={"event_seismic": True},
    ))
    for region in seismic_regions:
        edges.append(_edge(
            f"edge_seismic_field_{region.lower()}_to_gate",
            "seismic_program",
            f"seismic_field_{region.lower()}",
            "seismic_strong_quake_gate",
            "requires",
            1.0,
            [REGION_CENTERS_M[region], NEON_HOUSE_POSITION_M],
        ))
    edges.append(_edge(
        "edge_strong_gate_to_rescue",
        "seismic_program",
        "seismic_strong_quake_gate",
        "seismic_rescue_quest_gate",
        "triggers",
        1.0,
        [
            _offset_position(NEON_HOUSE_POSITION_M, -120, -80, 80),
            _offset_position(NEON_HOUSE_POSITION_M, 120, -80, 80),
        ],
    ))

    # --- Program migracji ---------------------------------------------------
    wolf_route = [
        _offset_position(REGION_CENTERS_M["Wroclaw"], 0, 0, 40),
        _offset_position(REGION_CENTERS_M["Poznan"], 0, 0, 40),
        _offset_position(REGION_CENTERS_M["Bydgoszcz"], 0, 0, 40),
        _offset_position(REGION_CENTERS_M["Gdansk"], 0, 0, 40),
    ]
    nodes.append(_node(
        "wolf_migration_path",
        "migration_program",
        "Ścieżka migracji wilków",
        "path",
        "migration",
        wolf_route[0],
        "Wroclaw",
        260,
        75,
        parameters={
            "command": {
                "system": "CreatureAI",
                "action": "FollowMigrationPath",
                "species": "Neonowy wilk",
            },
            "species": "Neonowy wilk",
            "waypoints": wolf_route,
            "corridor_radius_m": 260,
            "night_weight": 1.5,
        },
        condition={"event_title": "Migracja stworzeń"},
        field_shape="path_corridor",
    ))
    nodes.append(_node(
        "wolf_pack_field_wroclaw",
        "migration_program",
        "Pole stada wilków — Wrocław",
        "field",
        "migration",
        _offset_position(REGION_CENTERS_M["Wroclaw"], 0, 0, 80),
        "Wroclaw",
        650,
        65,
        parameters={
            "command": {
                "system": "CreatureAI",
                "action": "SetCreatureActivity",
                "species": "Neonowy wilk",
            },
            "species": "Neonowy wilk",
            "activity_multiplier": 1.15,
        },
    ))
    crow_route = [
        _offset_position(REGION_CENTERS_M["Gdansk"], 0, 0, 220),
        _offset_position(REGION_CENTERS_M["Olsztyn"], 0, 0, 220),
        _offset_position(REGION_CENTERS_M["Bialystok"], 0, 0, 220),
    ]
    nodes.append(_node(
        "crow_scout_path",
        "migration_program",
        "Ścieżka zwiadowcza kruków",
        "path",
        "migration",
        crow_route[0],
        "Gdansk",
        320,
        70,
        parameters={
            "command": {
                "system": "CreatureAI",
                "action": "FollowMigrationPath",
                "species": "Kruk runiczny",
            },
            "species": "Kruk runiczny",
            "waypoints": crow_route,
            "corridor_radius_m": 320,
        },
        field_shape="path_corridor",
    ))
    nodes.append(_node(
        "firefly_magic_field_olsztyn",
        "migration_program",
        "Pole świetlików — Mazury",
        "field",
        "migration",
        _offset_position(REGION_CENTERS_M["Olsztyn"], 0, 0, 100),
        "Olsztyn",
        700,
        60,
        parameters={
            "command": {
                "system": "CreatureAI",
                "action": "SetCreatureActivity",
                "species": "Świetlik runiczny",
            },
            "species": "Świetlik runiczny",
            "activity_multiplier": 1.3,
            "mana_aura": True,
        },
        condition={"magic_level_gte": 3},
    ))
    nodes.append(_node(
        "golem_guardian_field_bialystok",
        "migration_program",
        "Pole strażników puszczy",
        "field",
        "migration",
        _offset_position(REGION_CENTERS_M["Bialystok"], -350, 250, 100),
        "Bialystok",
        650,
        65,
        parameters={
            "command": {
                "system": "CreatureAI",
                "action": "GuardTerritory",
                "species": "Rdzawy golem",
            },
            "species": "Rdzawy golem",
            "territory": "Puszcza Białowieska",
        },
        condition={"vegetation_gte": 4},
    ))
    edges.append(_edge(
        "edge_wolf_field_to_path",
        "migration_program",
        "wolf_pack_field_wroclaw",
        "wolf_migration_path",
        "triggers",
        1.0,
        wolf_route,
    ))
    edges.append(_edge(
        "edge_crow_path_to_fireflies",
        "migration_program",
        "crow_scout_path",
        "firefly_magic_field_olsztyn",
        "data_flow",
        0.7,
        crow_route,
    ))

    # --- Program losu --------------------------------------------------------
    fate_origin = NEON_HOUSE_POSITION_M
    nodes.append(_node(
        "fate_deed_sensor",
        "fate_program",
        "Sensor czynów przy Domu NEON-a",
        "sensor",
        "fate",
        _offset_position(fate_origin, 0, 0, 160),
        "BielskoBiala",
        500,
        85,
        parameters={
            "command": {"system": "NeonWorldSubsystem", "action": "ObserveDeed"},
            "deed_weights_source": "UFateComponent::GetDeedWeight",
        },
        condition={"requires_deed_context": True},
    ))
    fate_nodes = [
        ("fate_pure_path", "Ścieżka czysta", -300, -350, "Pure", "Fate_Pure_Guardian", 30),
        ("fate_neutral_path", "Ścieżka neutralna", 0, 50, "Neutral", "Fate_Neutral_Path", 0),
        ("fate_guilty_path", "Ścieżka winna i odkupienie", 250, -350, "Guilty", "Fate_Guilty_Redemption", -30),
    ]
    for node_id, name, dx, dy, path, quest_id, threshold in fate_nodes:
        nodes.append(_node(
            node_id,
            "fate_program",
            name,
            "rule",
            "fate",
            _offset_position(fate_origin, dx, dy, 100),
            "BielskoBiala",
            160,
            80,
            parameters={
                "command": {
                    "system": "QuestComponent",
                    "action": "OfferQuest",
                    "quest_id": quest_id,
                },
                "fate_path": path,
                "morality_threshold": threshold,
            },
            condition={"fate_path": path},
        ))
        edges.append(_edge(
            f"edge_deed_sensor_to_{node_id}",
            "fate_program",
            "fate_deed_sensor",
            node_id,
            "decision_flow",
            1.0,
            [fate_origin, _offset_position(fate_origin, dx, dy, 100)],
        ))
    nodes.append(_node(
        "fate_quest_gate",
        "fate_program",
        "Bramka zadań losu",
        "gate",
        "fate",
        _offset_position(fate_origin, 0, 420, 140),
        "BielskoBiala",
        550,
        90,
        parameters={
            "command": {"system": "QuestComponent", "action": "ResolveFateQuest"},
            "qbrain_simulate_deed": True,
        },
        condition={"qbrain_projection_required": True},
    ))
    for node_id, *_rest in fate_nodes:
        edges.append(_edge(
            f"edge_{node_id}_to_gate",
            "fate_program",
            node_id,
            "fate_quest_gate",
            "decision_flow",
            1.0,
            [],
        ))

    # --- Program pogody -------------------------------------------------------
    nodes.append(_node(
        "weather_forecast_node",
        "weather_program",
        "Węzeł prognozy pogody Q-BRAIN",
        "forecast",
        "weather",
        _offset_position(NEON_HOUSE_POSITION_M, 0, -260, 180),
        "BielskoBiala",
        600,
        75,
        parameters={
            "command": {"system": "WeatherSubsystem", "action": "ApplyForecastWeights"},
            "forecast_source": "Q-BRAIN 4D",
        },
    ))
    weather_fields = [
        ("weather_storm_field_gdansk", "Pole burzy neonowej — Gdańsk", "Gdansk", "NeonStorm", 1.35),
        ("weather_snow_field_bielsko", "Pole śniegu — Beskidy", "BielskoBiala", "Snow", 1.25),
        ("weather_snow_field_rzeszow", "Pole śniegu — Bieszczady", "Rzeszow", "Snow", 1.2),
        ("weather_rain_field_poznan", "Pole deszczu — Warta", "Poznan", "Rain", 1.2),
        ("weather_rain_field_torun", "Pole deszczu — Wisła", "Torun", "Rain", 1.15),
        ("weather_clear_field_lublin", "Pole bezchmurnego nieba — Lublin", "Lublin", "Clear", 1.1),
    ]
    for node_id, name, region, weather, weight in weather_fields:
        nodes.append(_node(
            node_id,
            "weather_program",
            name,
            "field",
            "weather",
            _offset_position(REGION_CENTERS_M[region], 0, 0, 300),
            region,
            750,
            65,
            parameters={
                "command": {
                    "system": "WeatherSubsystem",
                    "action": "ApplyWeatherWeight",
                    "region": region,
                    "weather": weather,
                },
                "weather": weather,
                "weight": weight,
            },
        ))
        edges.append(_edge(
            f"edge_forecast_to_{node_id}",
            "weather_program",
            "weather_forecast_node",
            node_id,
            "data_flow",
            weight,
            [NEON_HOUSE_POSITION_M, REGION_CENTERS_M[region]],
        ))

    # --- Program czasu Q-BRAIN -------------------------------------------------
    nodes.append(_node(
        "qbrain_timeline_node",
        "qbrain_time_program",
        "Oś czasu Q-BRAIN 4D",
        "memory",
        "qbrain",
        _offset_position(NEON_HOUSE_POSITION_M, -260, 0, 220),
        "BielskoBiala",
        500,
        85,
        parameters={
            "command": {"system": "QBRAINSubsystem", "action": "ReadTimeline"},
            "time_is_computational_variable": True,
        },
    ))
    nodes.append(_node(
        "qbrain_projection_node",
        "qbrain_time_program",
        "Projekcja przyszłości Q-BRAIN",
        "forecast",
        "qbrain",
        _offset_position(NEON_HOUSE_POSITION_M, 0, 0, 280),
        "BielskoBiala",
        550,
        90,
        parameters={
            "command": {"system": "QBRAINSubsystem", "action": "ProjectVariants"},
            "projection_horizon_generations": 5,
            "variants": ["łagodny", "zrównoważony", "odważny"],
        },
    ))
    nodes.append(_node(
        "qbrain_decision_gate",
        "qbrain_time_program",
        "Bramka decyzji NEON-a",
        "gate",
        "qbrain",
        _offset_position(NEON_HOUSE_POSITION_M, 260, 0, 220),
        "BielskoBiala",
        500,
        95,
        parameters={
            "command": {"system": "NeonWorldSubsystem", "action": "ResolveProjectedDecision"},
            "self_critique": True,
        },
        condition={"qbrain_projection_required": True},
    ))
    edges.append(_edge(
        "edge_timeline_to_projection",
        "qbrain_time_program",
        "qbrain_timeline_node",
        "qbrain_projection_node",
        "data_flow",
        1.0,
        [],
    ))
    edges.append(_edge(
        "edge_projection_to_decision",
        "qbrain_time_program",
        "qbrain_projection_node",
        "qbrain_decision_gate",
        "decision_flow",
        1.0,
        [],
    ))
    for target, program_id in [
        ("seismic_strong_quake_gate", "seismic_program"),
        ("weather_forecast_node", "weather_program"),
        ("fate_quest_gate", "fate_program"),
        ("wolf_migration_path", "migration_program"),
    ]:
        edges.append(_edge(
            f"edge_qbrain_decision_to_{target}",
            program_id,
            "qbrain_decision_gate",
            target,
            "decision_flow",
            0.8,
            [NEON_HOUSE_POSITION_M],
        ))

    return {
        "version": QPY_VERSION,
        "model": "QPY SPATIAL",
        "definition": (
            "QPY SPATIAL — koncepcja programowania przestrzennego, w którym "
            "algorytmy i polecenia są rozmieszczane geometrycznie, zamiast "
            "występować wyłącznie jako liniowy tekst."
        ),
        "coordinate_system": {
            "units": "meters",
            "axes": {"x": "north", "y": "east", "z": "up"},
            "world_half_size_m": WORLD_HALF_SIZE_M,
            "region_size_m": REGION_SIZE_M,
            "ue_conversion": "meters * 100 = centimeters",
        },
        "qbrain_interface": {
            "model": "Q-BRAIN 4D",
            "time_coordinate": "t",
            "time_is_computational_variable": True,
            "endpoints": [
                "GET /qbrain/timeline",
                "POST /qbrain/project",
                "GET /qbrain/forecast",
                "POST /qbrain/simulate-deed",
            ],
        },
        "programs": programs,
        "nodes": nodes,
        "edges": edges,
        "execution_log": [],
        "conflict_history": [],
        "created_at": _now_iso(),
        "updated_at": _now_iso(),
    }


def ensure_qpy_state(state):
    """Uzupełnia stan NEON-a o QPY SPATIAL; zwraca True, gdy coś dodano."""
    qpy = state.get("qpy_spatial")
    if not isinstance(qpy, dict) or not qpy.get("nodes"):
        state["qpy_spatial"] = build_default_qpy_state(state)
        return True
    changed = False
    defaults = build_default_qpy_state(state)
    for key, value in defaults.items():
        if key not in qpy:
            qpy[key] = value
            changed = True
    if not isinstance(qpy.get("programs"), list):
        qpy["programs"] = defaults["programs"]
        changed = True
    if not isinstance(qpy.get("edges"), list):
        qpy["edges"] = defaults["edges"]
        changed = True
    qpy.setdefault("execution_log", [])
    qpy.setdefault("conflict_history", [])
    return changed


def program_view(state):
    ensure_qpy_state(state)
    qpy = copy.deepcopy(state["qpy_spatial"])
    qpy["ok"] = True
    qpy["generation"] = state.get("generation")
    qpy["time_context"] = qbrain_time_context(state)
    qpy["conflicts"] = detect_conflicts(state)
    qpy["qpy_object_table"] = copy.deepcopy(QPY_OBJECT_TABLE)
    qpy["qpy_control"] = _qpy_control_view(state)
    qpy["self_critique"] = {
        "conflict_count": len(qpy["conflicts"]),
        "errors": len([c for c in qpy["conflicts"] if c.get("severity") == "error"]),
        "warnings": len([c for c in qpy["conflicts"] if c.get("severity") == "warning"]),
        "principle": "Konflikty obiektów QPY są wykrywane jako samokrytyka NEON-a.",
    }
    qpy["admin_editing"] = {
        "node_endpoint": "POST /qpy/node (add/update/move/set_parameters; object_type Sphere/Node/Ring/Gate/Field/TimeNode)",
        "edge_endpoint": "POST /qpy/edge (add/update; object_type Link/Vector)",
        "self_critical": "edycje przechodzą SCI i księgę odpowiedzialności",
    }
    return qpy


def _node_by_id(qpy):
    return {node.get("id"): node for node in qpy.get("nodes", []) if isinstance(node, dict)}


def _field_strength(node, position, region):
    """Siła pola 0..1 dla pozycji; geometria zależy od kształtu pola."""
    pos = _position(position)
    node_pos = _position(node.get("position"))
    radius = max(1.0, _as_float(node.get("field_radius_m"), 1.0))
    shape = node.get("field_shape", "cylinder")
    if shape == "path_corridor":
        waypoints = [_position(p) for p in node.get("parameters", {}).get("waypoints", [])]
        corridor = _as_float(node.get("parameters", {}).get("corridor_radius_m"), radius)
        distance = _polyline_distance_2d(pos, waypoints or [node_pos])
        return _clamp(1.0 - distance / max(1.0, corridor), 0.0, 1.0)
    if shape == "box":
        dx = abs(pos["x"] - node_pos["x"])
        dy = abs(pos["y"] - node_pos["y"])
        dz = abs(pos["z"] - node_pos["z"])
        if dx > radius or dy > radius or dz > radius:
            return 0.0
        return _clamp(1.0 - max(dx, dy, dz) / radius, 0.0, 1.0)
    if shape == "sphere":
        distance = _distance_3d(pos, node_pos)
    else:  # cylinder: promień poziomy, wysokość tylko lekko tłumi pole
        horizontal = _distance_2d(pos, node_pos)
        vertical_factor = _clamp(1.0 - abs(pos["z"] - node_pos["z"]) / 5000.0, 0.65, 1.0)
        return _clamp((1.0 - horizontal / radius) * vertical_factor, 0.0, 1.0)
    return _clamp(1.0 - distance / radius, 0.0, 1.0)


def _time_window_active(node, time_ctx):
    window = node.get("time_window") if isinstance(node.get("time_window"), dict) else {}
    generation = time_ctx["generation"]
    generation_from = window.get("generation_from")
    generation_to = window.get("generation_to")
    if generation_from is not None and generation < _as_int(generation_from, 0):
        return False
    if generation_to is not None and generation > _as_int(generation_to, generation):
        return False
    hour_from = window.get("hour_from")
    hour_to = window.get("hour_to")
    if hour_from is not None and hour_to is not None:
        hour = time_ctx["hour"]
        start = _as_float(hour_from)
        end = _as_float(hour_to)
        if start <= end:
            return start <= hour < end
        return hour >= start or hour < end
    return True


def _condition_matches(state, node, region, context, time_ctx):
    condition = node.get("condition") if isinstance(node.get("condition"), dict) else {}
    if not condition:
        return True
    region_state = _region_state(state, node.get("region") or region)
    if condition.get("always_safe") and node.get("region") in ALWAYS_SEISMIC_SAFE:
        return True
    if "seismic_activity_gt" in condition:
        if _as_int(region_state.get("seismic_activity"), 0) <= _as_int(condition["seismic_activity_gt"], 0):
            return False
    if "magic_level_gte" in condition:
        if _as_int(region_state.get("magic_level"), 0) < _as_int(condition["magic_level_gte"], 0):
            return False
    if "vegetation_gte" in condition:
        if _as_int(region_state.get("vegetation"), 0) < _as_int(condition["vegetation_gte"], 0):
            return False
    if "event_title" in condition:
        event = state.get("event") or {}
        if event.get("title") != condition["event_title"] and not context.get("force_event_match"):
            # Ścieżka migracji pozostaje geometrią programu także poza wydarzeniem,
            # ale pełną aktywację dostaje przy wydarzeniu migracji.
            if node.get("type") != "path":
                return False
    if condition.get("event_seismic"):
        event = state.get("event") or {}
        magnitude = _as_float(context.get("magnitude"), _as_float(event.get("magnitude"), 0.0))
        min_magnitude = _as_float(node.get("parameters", {}).get("min_magnitude"), 0.0)
        if not (event.get("seismic") or context.get("seismic_event")) or magnitude < min_magnitude:
            return False
    if condition.get("requires_deed_context"):
        if not context.get("deed") and not context.get("player"):
            return False
    if "fate_path" in condition:
        fate_path = context.get("fate_path")
        if not fate_path:
            morality = _as_float(context.get("morality"), 0.0)
            fate_path = "Pure" if morality >= 30 else ("Guilty" if morality <= -30 else "Neutral")
        if fate_path != condition["fate_path"]:
            return False
    if condition.get("qbrain_projection_required"):
        if time_ctx.get("projection_horizon_generations", 0) <= 0:
            return False
    return True


def _node_command(node, strength, signal, region):
    params = node.get("parameters") if isinstance(node.get("parameters"), dict) else {}
    command = copy.deepcopy(params.get("command")) if isinstance(params.get("command"), dict) else {}
    command.setdefault("system", {
        "seismic": "SeismicSubsystem",
        "weather": "WeatherSubsystem",
        "fate": "QuestComponent",
        "migration": "CreatureAI",
        "qbrain": "QBRAINSubsystem",
        "portal": "NeonWorldSubsystem",
        "evolution": "NeonWorldSubsystem",
    }.get(node.get("domain"), "NeonWorldSubsystem"))
    command.setdefault("action", "ExecuteSpatialNode")
    command.update({
        "node_id": node.get("id"),
        "program_id": node.get("program_id"),
        "domain": node.get("domain"),
        "region": node.get("region") or region,
        "field_strength": round(strength, 4),
        "signal": round(signal, 4),
        "priority": node.get("priority", 0),
        "parameters": {
            key: copy.deepcopy(value)
            for key, value in params.items()
            if key != "command"
        },
    })
    return command


def detect_conflicts(state, evaluation=None):
    """Wykrywa konflikty pól i grafu QPY; NEON dostaje rekomendacje samokrytyki."""
    ensure_qpy_state(state)
    qpy = state["qpy_spatial"]
    nodes = [n for n in qpy.get("nodes", []) if isinstance(n, dict)]
    edges = [e for e in qpy.get("edges", []) if isinstance(e, dict)]
    by_id = _node_by_id(qpy)
    conflicts = []

    def add_conflict(kind, severity, node_ids, description, recommendation, resolution):
        conflicts.append({
            "id": f"qpy_conflict_{len(conflicts) + 1}",
            "kind": kind,
            "severity": severity,
            "nodes": node_ids,
            "description": description,
            "recommendation": recommendation,
            "resolution": resolution,
            "detected_at": _now_iso(),
        })

    for node in nodes:
        pos = _position(node.get("position"))
        node_id = node.get("id")
        if abs(pos["x"]) > WORLD_HALF_SIZE_M or abs(pos["y"]) > WORLD_HALF_SIZE_M:
            add_conflict(
                "node_outside_world",
                "error",
                [node_id],
                f"Węzeł {node_id} leży poza światem 7,5 x 7,5 km.",
                "Przesuń węzeł do granic świata albo usuń go z programu.",
                "node_disabled_by_safety",
            )
        geometric_region = region_at_position(pos)
        if node.get("region") and node.get("region") != geometric_region:
            add_conflict(
                "region_geometry_mismatch",
                "warning",
                [node_id],
                f"Węzeł {node_id} deklaruje region {node.get('region')}, ale geometria wskazuje {geometric_region}.",
                "Ustaw region zgodnie z pozycją albo przesuń węzeł do deklarowanego regionu.",
                "geometry_wins",
            )
        params = node.get("parameters") if isinstance(node.get("parameters"), dict) else {}
        command = params.get("command") if isinstance(params.get("command"), dict) else {}
        destructive = bool(params.get("destructive") or command.get("destructive"))
        if node.get("domain") == "seismic" and destructive:
            region = node.get("region") or geometric_region
            if region in ALWAYS_SEISMIC_SAFE or _seismic_activity(state, region) <= 0:
                add_conflict(
                    "seismic_field_in_safe_region",
                    "error",
                    [node_id],
                    f"Niszczące pole sejsmiczne {node_id} działa w regionie bezpiecznym {region}.",
                    "Przenieś pole do regionu sejsmicznego albo zmień je w pole ochronne.",
                    "safety_guard_wins",
                )
            # Pole nie może niszczyć w sąsiednim regionie bezpiecznym.
            radius = _as_float(node.get("field_radius_m"), 0.0)
            for safe_region in ALWAYS_SEISMIC_SAFE:
                if _distance_2d(pos, REGION_CENTERS_M[safe_region]) < radius + REGION_HALF_SIZE_M:
                    # Samo dotknięcie granicy nie jest zniszczeniem; konflikt tylko przy realnym wejściu pola.
                    if _distance_2d(pos, REGION_CENTERS_M[safe_region]) < radius + REGION_HALF_SIZE_M - 1.0:
                        add_conflict(
                            "seismic_field_crosses_safe_region",
                            "warning",
                            [node_id, f"seismic_guard_{safe_region.lower()}"],
                            f"Pole {node_id} może sięgać regionu bezpiecznego {safe_region}.",
                            "Ogranicz promień pola albo zostaw rozstrzygnięcie polu ochronnemu.",
                            "safety_guard_wins",
                        )

    # Przecięcia pól o sprzecznych poleceniach dla tego samego systemu/akcji.
    for i, left in enumerate(nodes):
        for right in nodes[i + 1:]:
            if left.get("domain") != right.get("domain"):
                continue
            left_pos = _position(left.get("position"))
            right_pos = _position(right.get("position"))
            distance = _distance_2d(left_pos, right_pos)
            overlap = distance < _as_float(left.get("field_radius_m")) + _as_float(right.get("field_radius_m"))
            if not overlap:
                continue
            left_params = left.get("parameters", {}) if isinstance(left.get("parameters"), dict) else {}
            right_params = right.get("parameters", {}) if isinstance(right.get("parameters"), dict) else {}
            left_cmd = left_params.get("command", {}) if isinstance(left_params.get("command"), dict) else {}
            right_cmd = right_params.get("command", {}) if isinstance(right_params.get("command"), dict) else {}
            contradictory = False
            reason = ""
            if left.get("domain") == "weather":
                if left_params.get("weather") and right_params.get("weather") and left_params["weather"] != right_params["weather"]:
                    contradictory = True
                    reason = f"pogoda {left_params['weather']} kontra {right_params['weather']}"
            elif left.get("domain") == "seismic":
                left_destructive = bool(left_params.get("destructive") or left_cmd.get("destructive"))
                right_destructive = bool(right_params.get("destructive") or right_cmd.get("destructive"))
                if left_destructive != right_destructive and (left_cmd.get("action") == "ForbidSeismicDestruction" or right_cmd.get("action") == "ForbidSeismicDestruction"):
                    contradictory = True
                    reason = "pole sejsmiczne kontra pole ochronne"
            elif left.get("domain") == "fate":
                if left_params.get("fate_path") and right_params.get("fate_path") and left_params["fate_path"] != right_params["fate_path"]:
                    contradictory = True
                    reason = f"ścieżka {left_params['fate_path']} kontra {right_params['fate_path']}"
            elif left_cmd.get("system") == right_cmd.get("system") and left_cmd.get("action") == right_cmd.get("action"):
                shared_keys = set(left_params) & set(right_params)
                differing = [k for k in shared_keys if left_params[k] != right_params[k] and k != "command"]
                if differing:
                    contradictory = True
                    reason = "różne parametry: " + ", ".join(sorted(differing))
            if contradictory:
                winner = left if _as_int(left.get("priority")) >= _as_int(right.get("priority")) else right
                if left.get("domain") == "seismic":
                    guards = [n for n in (left, right) if (n.get("parameters", {}).get("command", {}) or {}).get("action") == "ForbidSeismicDestruction"]
                    if guards:
                        winner = guards[0]
                add_conflict(
                    "overlapping_contradictory_fields",
                    "warning",
                    [left.get("id"), right.get("id")],
                    f"Pola {left.get('id')} i {right.get('id')} przecinają się: {reason}.",
                    "NEON powinien rozdzielić pola, zmienić priorytet albo dodać bramkę rozstrzygającą.",
                    f"winner:{winner.get('id')}",
                )

    # Cykle decyzyjne bez bramki czasowej.
    graph = {}
    for edge in edges:
        if edge.get("type") in ("decision_flow", "triggers", "requires"):
            graph.setdefault(edge.get("from"), []).append(edge.get("to"))
    visited = set()
    stack = []

    def visit(node_id):
        if node_id in stack:
            cycle = stack[stack.index(node_id):] + [node_id]
            has_time_gate = any(
                (by_id.get(item, {}).get("time_window") or {}).get("generation_to") is not None
                or (by_id.get(item, {}).get("condition") or {}).get("qbrain_projection_required")
                for item in cycle
            )
            if not has_time_gate:
                add_conflict(
                    "decision_cycle_without_time_gate",
                    "warning",
                    cycle,
                    "Cykl decyzyjny QPY nie ma bramki czasowej Q-BRAIN.",
                    "Dodaj bramkę Q-BRAIN albo usuń jedną krawędź decyzyjną.",
                    "cycle_blocked_until_time_gate",
                )
            return
        if node_id in visited:
            return
        visited.add(node_id)
        stack.append(node_id)
        for target in graph.get(node_id, []):
            visit(target)
        stack.pop()

    for node_id in list(graph):
        visit(node_id)

    # Akcje bez źródła sygnału.
    incoming = {edge.get("to") for edge in edges}
    for node in nodes:
        if node.get("type") in ("action", "quest") and node.get("id") not in incoming:
            add_conflict(
                "orphan_action",
                "warning",
                [node.get("id")],
                f"Akcja {node.get('id')} nie ma wejścia sygnału w grafie QPY.",
                "Połącz akcję z sensorem, regułą albo bramką.",
                "action_requires_signal",
            )

    # Konflikty języka sterowania Q-BRAIN: Gate/TimeNode/Link jako operatory.
    for node in nodes:
        params = node.get("parameters") if isinstance(node.get("parameters"), dict) else {}
        qpy_object = node.get("qpy_object") if isinstance(node.get("qpy_object"), dict) else {}
        object_type = _normalize_object_type(
            qpy_object.get("object_type") or node.get("object_type") or params.get("qpy_object_type"))
        if object_type == "Gate" and (params.get("metric") is None or params.get("threshold") is None):
            add_conflict(
                "qpy_gate_missing_condition",
                "warning",
                [node.get("id")],
                f"Gate {node.get('id')} nie ma kompletnego warunku logicznego (metric/threshold).",
                "Ustaw parametry Gate: metric, operator i threshold przez POST /qpy/node operation=set_parameters.",
                "gate_uses_defaults_until_parameters_set",
            )
        if object_type == "TimeNode":
            t_generation = params.get("t_generation", params.get("generation"))
            horizon = _as_int(params.get("horizon_generations"), 5)
            current_generation = _as_int(state.get("generation"), 0)
            if t_generation is None or not (current_generation <= _as_int(t_generation, -1) <= current_generation + max(1, horizon)):
                add_conflict(
                    "qpy_timenode_out_of_horizon",
                    "warning",
                    [node.get("id")],
                    f"TimeNode {node.get('id')} nie wskazuje kroku t w horyzoncie projekcji.",
                    "Ustaw t_generation w zakresie bieżące pokolenie..bieżące+horyzont.",
                    "timenode_ignored_until_step_set",
                )
        if object_type == "Field" and params.get("destructive") and node.get("domain") == "seismic":
            region = node.get("region") or region_at_position(_position(node.get("position")))
            if region in ALWAYS_SEISMIC_SAFE:
                add_conflict(
                    "qpy_field_destructive_in_safe_region",
                    "error",
                    [node.get("id")],
                    f"Field {node.get('id')} jest niszczącym polem sejsmicznym w regionie bezpiecznym {region}.",
                    "Przenieś Field do regionu sejsmicznego albo zmień go w pole ochronne.",
                    "safety_guard_wins",
                )
    for edge in edges:
        params = edge.get("parameters") if isinstance(edge.get("parameters"), dict) else {}
        qpy_object = edge.get("qpy_object") if isinstance(edge.get("qpy_object"), dict) else {}
        object_type = _normalize_object_type(
            qpy_object.get("object_type") or edge.get("object_type") or params.get("qpy_object_type"))
        if object_type in ("Link", "Vector") and (edge.get("from") not in by_id or edge.get("to") not in by_id):
            add_conflict(
                "qpy_link_missing_object",
                "error",
                [edge.get("id"), edge.get("from"), edge.get("to")],
                f"{object_type} {edge.get('id')} łączy nieistniejący obiekt QPY.",
                "Połącz istniejące obiekty albo usuń relację.",
                "link_ignored_until_objects_exist",
            )

    if evaluation and isinstance(evaluation.get("blocked_nodes"), list):
        for blocked in evaluation["blocked_nodes"]:
            if blocked.get("reason") == "inhibited_by_safety_guard":
                add_conflict(
                    "runtime_safety_inhibition",
                    "info",
                    [blocked.get("node_id"), blocked.get("blocked_by")],
                    f"Węzeł {blocked.get('node_id')} został zatrzymany przez pole ochronne {blocked.get('blocked_by')}.",
                    "To prawidłowe działanie reguły bezpieczeństwa; NEON nie musi zmieniać programu.",
                    "safety_guard_wins",
                )
    return conflicts


def evaluate_program(state, payload=None):
    """Wykonuje program QPY dla pozycji/regionu/czasu i zwraca polecenia."""
    ensure_qpy_state(state)
    payload = payload if isinstance(payload, dict) else {}
    qpy = state["qpy_spatial"]
    nodes = [n for n in qpy.get("nodes", []) if isinstance(n, dict)]
    edges = [e for e in qpy.get("edges", []) if isinstance(e, dict)]
    by_id = _node_by_id(qpy)
    time_ctx = qbrain_time_context(state, payload)

    raw_position = payload.get("position") or payload.get("location") or {}
    if not raw_position and payload.get("region"):
        region_name = str(payload["region"])
        raw_position = REGION_CENTERS_M.get(region_name, NEON_HOUSE_POSITION_M)
    position = _position(raw_position, NEON_HOUSE_POSITION_M)
    region = str(payload.get("region") or region_at_position(position))
    geometric_region = region_at_position(position)
    context = payload.get("context") if isinstance(payload.get("context"), dict) else {}
    for key in ("deed", "player", "morality", "fate_path", "magnitude", "seismic_event", "species"):
        if key in payload and key not in context:
            context[key] = payload[key]

    direct_strength = {}
    direct_active = {}
    inactive_reasons = {}
    for node in nodes:
        node_id = node.get("id")
        if not node.get("enabled", True):
            inactive_reasons[node_id] = "disabled"
            continue
        if not _time_window_active(node, time_ctx):
            inactive_reasons[node_id] = "outside_qbrain_time_window"
            continue
        if not _condition_matches(state, node, region, context, time_ctx):
            inactive_reasons[node_id] = "condition_not_met"
            continue
        strength = _field_strength(node, position, region)
        # Węzły programowe przy Domu NEON-a mogą działać przez krawędzie,
        # ale bezpośrednia aktywacja wymaga pola albo zgodności regionu.
        region_match = node.get("region") in (region, geometric_region)
        if strength > 0 or (region_match and node.get("type") in ("sensor", "rule", "gate", "forecast", "memory")):
            direct_strength[node_id] = max(strength, 0.35 if region_match else 0.0)
            direct_active[node_id] = True
        else:
            inactive_reasons[node_id] = "outside_field"

    # Propagacja sygnałów po krawędziach. Krawędź jest geometrią programu:
    # sygnał może aktywować bramkę przy Domu NEON-a także poza jej polem,
    # jeżeli źródło jest aktywne i cel spełnia czas oraz warunek.
    signals = {node_id: strength for node_id, strength in direct_strength.items()}
    active = set(direct_active)
    propagation = []
    for _round in range(8):
        changed = False
        for edge in edges:
            source_id = edge.get("from")
            target_id = edge.get("to")
            if source_id not in active or target_id not in by_id:
                continue
            target = by_id[target_id]
            if not target.get("enabled", True):
                continue
            # Sygnał po krawędzi nie omija geometrii pól i ścieżek:
            # pole działa tylko w zasięgu/regionie. Bramki, akcje, zadania,
            # prognozy i pamięć mogą przyjąć sygnał zdalnie.
            target_strength = _field_strength(target, position, region)
            target_region_match = target.get("region") in (region, geometric_region)
            remotely_addressable = target.get("type") in ("gate", "action", "quest", "forecast", "memory")
            if not remotely_addressable and target_strength <= 0 and not target_region_match:
                continue
            if not _time_window_active(target, time_ctx):
                continue
            if not _condition_matches(state, target, region, context, time_ctx):
                continue
            weight = _as_float(edge.get("weight"), 1.0)
            incoming = signals.get(source_id, 0.0) * weight
            if edge.get("type") == "inhibits":
                continue
            if edge.get("type") == "amplifies":
                incoming *= 1.25
            if incoming <= 0:
                continue
            previous = signals.get(target_id, 0.0)
            new_signal = max(previous, _clamp(incoming, 0.0, 1.0), target_strength)
            if target_id not in active or new_signal > previous + 0.001:
                active.add(target_id)
                signals[target_id] = new_signal
                propagation.append({
                    "edge_id": edge.get("id"),
                    "from": source_id,
                    "to": target_id,
                    "type": edge.get("type"),
                    "signal": round(new_signal, 4),
                })
                changed = True
        if not changed:
            break

    # Hamowanie: pola ochronne i krawędzie inhibits zatrzymują polecenia.
    blocked = []
    inhibited_by = {}
    for edge in edges:
        if edge.get("type") != "inhibits":
            continue
        source_id = edge.get("from")
        target_id = edge.get("to")
        if source_id in active and target_id in active:
            source = by_id[source_id]
            target = by_id[target_id]
            if _as_int(source.get("priority")) >= _as_int(target.get("priority")):
                inhibited_by[target_id] = source_id
    for node_id in list(active):
        node = by_id[node_id]
        params = node.get("parameters", {}) if isinstance(node.get("parameters"), dict) else {}
        command = params.get("command", {}) if isinstance(params.get("command"), dict) else {}
        destructive = bool(params.get("destructive") or command.get("destructive"))
        if node.get("domain") == "seismic" and destructive:
            node_region = node.get("region") or geometric_region
            if node_region in ALWAYS_SEISMIC_SAFE or _seismic_activity(state, node_region) <= 0:
                inhibited_by[node_id] = f"seismic_guard_{node_region.lower()}"
            elif region in ALWAYS_SEISMIC_SAFE:
                inhibited_by[node_id] = f"seismic_guard_{region.lower()}"
    for node_id, blocker in inhibited_by.items():
        if node_id in active:
            active.remove(node_id)
            blocked.append({
                "node_id": node_id,
                "blocked_by": blocker,
                "reason": "inhibited_by_safety_guard" if str(blocker).startswith("seismic_guard") else "inhibited_by_edge",
            })

    active_nodes = []
    commands = []
    for node_id in sorted(active, key=lambda item: (-_as_int(by_id[item].get("priority")), item)):
        node = by_id[node_id]
        strength = direct_strength.get(node_id, _field_strength(node, position, region))
        signal = signals.get(node_id, strength)
        active_nodes.append({
            "id": node_id,
            "name": node.get("name"),
            "type": node.get("type"),
            "domain": node.get("domain"),
            "region": node.get("region"),
            "field_strength": round(strength, 4),
            "signal": round(signal, 4),
            "priority": node.get("priority"),
        })
        if node.get("type") in ("action", "field", "rule", "gate", "quest", "path", "forecast"):
            commands.append(_node_command(node, strength, signal, region))

    # Agregaty dla systemów gry.
    seismic_risk_modifier = 1.0
    seismic_destruction_allowed = _seismic_activity(state, region) > 0 and region not in ALWAYS_SEISMIC_SAFE
    weather_weights = {}
    migration_routes = []
    fate_quests = []
    for command in commands:
        params = command.get("parameters", {})
        if command.get("domain") == "seismic":
            if command.get("action") == "ForbidSeismicDestruction":
                seismic_destruction_allowed = False
                seismic_risk_modifier = 0.0
            elif "risk_modifier" in params:
                seismic_risk_modifier *= _as_float(params.get("risk_modifier"), 1.0)
        if command.get("domain") == "weather" and params.get("weather"):
            weather_weights[params["weather"]] = round(
                weather_weights.get(params["weather"], 1.0) * _as_float(params.get("weight"), 1.0), 4
            )
        if command.get("domain") == "migration" and params.get("waypoints"):
            migration_routes.append({
                "species": params.get("species"),
                "node_id": command.get("node_id"),
                "waypoints": params.get("waypoints"),
                "corridor_radius_m": params.get("corridor_radius_m"),
            })
        if command.get("action") == "OfferQuest" and command.get("quest_id"):
            fate_quests.append(command["quest_id"])

    result = {
        "ok": True,
        "model": "QPY SPATIAL",
        "position": position,
        "region": region,
        "geometric_region": geometric_region,
        "time_context": time_ctx,
        "active_nodes": active_nodes,
        "commands": commands,
        "propagation": propagation,
        "blocked_nodes": blocked,
        "inactive_reasons": inactive_reasons,
        "system_outputs": {
            "seismic": {
                "region": region,
                "activity": _seismic_activity(state, region),
                "destruction_allowed": seismic_destruction_allowed,
                "risk_modifier": round(_clamp(seismic_risk_modifier, 0.0, 3.0), 4),
                "qbrain_risk": time_ctx["forecast"].get("seismic_risk", {}).get(region, 0.0),
            },
            "weather": {"weights": weather_weights},
            "migration": {"routes": migration_routes},
            "fate": {"quest_ids": fate_quests},
        },
    }
    result["conflicts"] = detect_conflicts(state, result)
    result["qpy_control"] = _qpy_control_view(
        state,
        projection=(time_ctx.get("forecast") or {}).get("projection") if isinstance(time_ctx.get("forecast"), dict) else None,
        forecast=time_ctx.get("forecast"),
        input_signals=context,
    )
    result["self_critique"] = {
        "conflict_count": len(result["conflicts"]),
        "errors": len([c for c in result["conflicts"] if c.get("severity") == "error"]),
        "warnings": len([c for c in result["conflicts"] if c.get("severity") == "warning"]),
        "action_gate": "block_action" if any(c.get("severity") == "error" for c in result["conflicts"]) else (
            "allow_with_caution" if result["conflicts"] else "allow_action"),
        "principle": "Konflikty obiektów QPY są samokrytyką NEON-a; pola ochronne wygrywają z niszczącymi polami w regionach bezpiecznych.",
    }

    log_entry = {
        "timestamp": _now_iso(),
        "generation": time_ctx["generation"],
        "position": position,
        "region": region,
        "active_nodes": [item["id"] for item in active_nodes],
        "commands": [item.get("action") for item in commands],
        "blocked_nodes": blocked,
        "conflicts": len(result["conflicts"]),
    }
    qpy.setdefault("execution_log", []).append(log_entry)
    qpy["execution_log"] = qpy["execution_log"][-EXECUTION_LOG_MAX:]
    if result["conflicts"]:
        qpy.setdefault("conflict_history", []).append({
            "timestamp": _now_iso(),
            "generation": time_ctx["generation"],
            "conflicts": result["conflicts"],
        })
        qpy["conflict_history"] = qpy["conflict_history"][-CONFLICT_HISTORY_MAX:]
    qpy["updated_at"] = _now_iso()
    return result


def _validate_node_payload(state, payload):
    if not isinstance(payload, dict):
        return None, "Ciało żądania musi być obiektem JSON."
    actor = str(payload.get("actor") or payload.get("from") or payload.get("author") or "Marcus").strip()
    if actor not in ("Marcus", "NEON") and payload.get("admin") is not True:
        return None, "Węzły QPY może dodawać tylko admin Marcus albo NEON."
    qpy = state["qpy_spatial"]
    program_id = _clean_id(payload.get("program_id") or payload.get("program"), "admin_program")
    program_ids = {p.get("id") for p in qpy.get("programs", []) if isinstance(p, dict)}
    if program_id not in program_ids:
        qpy["programs"].append({
            "id": program_id,
            "name": str(payload.get("program_name") or program_id),
            "domain": str(payload.get("domain") or "generic"),
            "description": "Program dodany przez admina w przestrzeni świata.",
            "version": 1,
            "enabled": True,
        })
    object_type = _object_type_from_payload(payload)
    raw_type = str(payload.get("type") or "").strip()
    if object_type and object_type in QPY_OBJECT_TO_NODE_TYPE:
        node_type = QPY_OBJECT_TO_NODE_TYPE[object_type]
        if raw_type in NODE_TYPES:
            node_type = raw_type
    else:
        node_type = raw_type or "rule"
    if node_type not in NODE_TYPES:
        return None, f"Nieznany typ węzła: {node_type}."
    domain = str(payload.get("domain") or "generic").strip()
    if domain not in DOMAINS:
        return None, f"Nieznana domena węzła: {domain}."
    position = _position(payload.get("position") or payload.get("location"))
    if abs(position["x"]) > WORLD_HALF_SIZE_M or abs(position["y"]) > WORLD_HALF_SIZE_M:
        return None, "Pozycja węzła jest poza światem 7,5 x 7,5 km."
    region = str(payload.get("region") or region_at_position(position))
    if region not in REGION_CENTERS_M:
        return None, f"Nieznany region: {region}."
    geometric_region = region_at_position(position)
    # Geometria jest źródłem prawdy: region deklarowany nie może przeczyć pozycji.
    region = geometric_region
    node_id = _clean_id(payload.get("id") or payload.get("node_id"), f"qpy_node_{len(qpy.get('nodes', [])) + 1}")
    if any(node.get("id") == node_id for node in qpy.get("nodes", [])):
        return None, f"Węzeł o id {node_id} już istnieje."
    field_shape = str(payload.get("field_shape") or "cylinder")
    if field_shape not in FIELD_SHAPES:
        return None, f"Nieznany kształt pola: {field_shape}."
    radius = _as_float(payload.get("field_radius_m", payload.get("radius_m")), 500.0)
    if radius <= 0 or radius > 3750:
        return None, "Promień pola musi mieścić się w zakresie 1..3750 m."
    parameters = payload.get("parameters") if isinstance(payload.get("parameters"), dict) else {}
    parameters = dict(parameters)
    if isinstance(payload.get("object_parameters"), dict):
        parameters.update(payload["object_parameters"])
    for key in ("metric", "operator", "threshold", "t_generation", "horizon_generations",
                "pass_scenario_temperature", "pass_uncertainty_modifier", "pass_risk_penalty",
                "fail_scenario_temperature", "fail_uncertainty_modifier", "fail_risk_penalty",
                "destructive", "seismic_guard", "stage"):
        if key in payload and key not in parameters:
            parameters[key] = payload[key]
    if object_type:
        parameters["qpy_object_type"] = object_type
        parameters.setdefault("qpy_control", True)
        if object_type == "Sphere":
            field_shape = "sphere"
        if object_type == "TimeNode":
            parameters.setdefault("t_generation", int(state.get("generation", 0)) + 5)
            parameters.setdefault("horizon_generations", 5)
    if "command" in payload and isinstance(payload["command"], dict):
        parameters["command"] = payload["command"]
    condition = payload.get("condition") if isinstance(payload.get("condition"), dict) else {}
    time_window = payload.get("time_window") if isinstance(payload.get("time_window"), dict) else None
    node = _node(
        node_id,
        program_id,
        str(payload.get("name") or node_id),
        node_type,
        domain,
        position,
        region,
        radius,
        _as_int(payload.get("priority"), 50),
        parameters=parameters,
        condition=condition,
        field_shape=field_shape,
        time_window=time_window,
        source=actor,
    )
    node["enabled"] = bool(payload.get("enabled", True))
    if object_type:
        node["object_type"] = object_type
        node["qpy_object"] = _qpy_object_metadata(object_type, payload)
        node["field_shape"] = field_shape
    return node, None


def _actor_from_payload(payload):
    payload = payload if isinstance(payload, dict) else {}
    raw = payload.get("actor") or payload.get("author") or payload.get("admin_actor")
    if raw is None:
        return "Marcus"
    actor = str(raw).strip()
    if actor in ("Marcus", "NEON"):
        return actor
    if payload.get("admin") is True:
        return "Marcus"
    return None


def _update_node(state, payload):
    actor = _actor_from_payload(payload)
    if actor is None:
        return {"ok": False, "error": "Węzły QPY może edytować tylko admin Marcus albo NEON."}
    qpy = state["qpy_spatial"]
    node_id = _clean_id(payload.get("id") or payload.get("node_id") or payload.get("object_id"), "")
    node = next((n for n in qpy.get("nodes", []) if n.get("id") == node_id), None)
    if node is None:
        return {"ok": False, "error": f"Węzeł o id {node_id} nie istnieje."}
    operation = str(payload.get("operation") or "update")
    before = copy.deepcopy(node)
    if "position" in payload or "location" in payload:
        position = _position(payload.get("position") or payload.get("location"), node.get("position"))
        if abs(position["x"]) > WORLD_HALF_SIZE_M or abs(position["y"]) > WORLD_HALF_SIZE_M:
            return {"ok": False, "error": "Pozycja węzła jest poza światem 7,5 x 7,5 km."}
        node["position"] = position
        node["region"] = region_at_position(position)
    if "region" in payload and "position" not in payload and "location" not in payload:
        region = str(payload.get("region"))
        if region not in REGION_CENTERS_M:
            return {"ok": False, "error": f"Nieznany region: {region}."}
        node["region"] = region_at_position(node.get("position"))
    if "name" in payload:
        node["name"] = str(payload.get("name") or node["id"])
    if "domain" in payload:
        domain = str(payload.get("domain"))
        if domain not in DOMAINS:
            return {"ok": False, "error": f"Nieznana domena węzła: {domain}."}
        node["domain"] = domain
    if "priority" in payload:
        node["priority"] = _as_int(payload.get("priority"), node.get("priority", 50))
    if "enabled" in payload:
        node["enabled"] = bool(payload.get("enabled"))
    if "field_radius_m" in payload or "radius_m" in payload:
        radius = _as_float(payload.get("field_radius_m", payload.get("radius_m")), node.get("field_radius_m", 500.0))
        if radius <= 0 or radius > 3750:
            return {"ok": False, "error": "Promień pola musi mieścić się w zakresie 1..3750 m."}
        node["field_radius_m"] = float(radius)
    if "field_shape" in payload:
        field_shape = str(payload.get("field_shape"))
        if field_shape not in FIELD_SHAPES:
            return {"ok": False, "error": f"Nieznany kształt pola: {field_shape}."}
        node["field_shape"] = field_shape
    parameters = node.get("parameters") if isinstance(node.get("parameters"), dict) else {}
    parameters = dict(parameters)
    if isinstance(payload.get("parameters"), dict):
        parameters.update(payload["parameters"])
    if isinstance(payload.get("object_parameters"), dict):
        parameters.update(payload["object_parameters"])
    for key in ("metric", "operator", "threshold", "t_generation", "horizon_generations",
                "pass_scenario_temperature", "pass_uncertainty_modifier", "pass_risk_penalty",
                "fail_scenario_temperature", "fail_uncertainty_modifier", "fail_risk_penalty",
                "destructive", "seismic_guard", "stage"):
        if key in payload:
            parameters[key] = payload[key]
    object_type = _object_type_from_payload(payload) or _normalize_object_type(
        (node.get("qpy_object") or {}).get("object_type") if isinstance(node.get("qpy_object"), dict) else node.get("object_type"))
    if object_type:
        parameters["qpy_object_type"] = object_type
        parameters.setdefault("qpy_control", True)
        node["object_type"] = object_type
        node["qpy_object"] = _qpy_object_metadata(object_type, {**payload, "parameters": parameters})
        if object_type in QPY_OBJECT_TO_NODE_TYPE and "type" not in payload:
            node["type"] = QPY_OBJECT_TO_NODE_TYPE[object_type]
    node["parameters"] = parameters
    if isinstance(payload.get("condition"), dict):
        node["condition"] = dict(payload["condition"])
    if isinstance(payload.get("time_window"), dict):
        node["time_window"] = dict(payload["time_window"])
    node["updated_at"] = _now_iso()
    qpy["updated_at"] = _now_iso()
    conflicts = detect_conflicts(state)
    edit_summary = {
        "operation": operation, "id": node_id, "object_type": object_type,
        "before": {"position": before.get("position"), "parameters": before.get("parameters")},
        "after": {"position": node.get("position"), "parameters": node.get("parameters")},
    }
    self_critical = _self_critical_qpy_edit(state, edit_summary, conflicts, actor=actor)
    return {
        "ok": True,
        "operation": operation,
        "node": copy.deepcopy(node),
        "conflicts": conflicts,
        "self_critical": self_critical,
        "responsibility_decision_id": self_critical.get("responsibility_decision_id"),
        "qpy_control": _qpy_control_view(state),
        "neon_message": f"NEON zaktualizował obiekt QPY {node_id} ({operation}); bramka samokrytyki: {self_critical.get('action_gate')}.",
    }


def add_node(state, payload):
    ensure_qpy_state(state)
    if isinstance(payload, dict) and str(payload.get("operation") or "add") in ("update", "move", "set_parameters"):
        return _update_node(state, payload)
    node, error = _validate_node_payload(state, payload)
    if error:
        return {"ok": False, "error": error}
    state["qpy_spatial"]["nodes"].append(node)
    state["qpy_spatial"]["updated_at"] = _now_iso()
    conflicts = detect_conflicts(state)
    actor = _actor_from_payload(payload) or "Marcus"
    edit_summary = {
        "operation": "add", "id": node.get("id"), "object_type": node.get("object_type"),
        "node": {"type": node.get("type"), "domain": node.get("domain"), "region": node.get("region"),
                 "position": node.get("position"), "parameters": node.get("parameters")},
    }
    self_critical = _self_critical_qpy_edit(state, edit_summary, conflicts, actor=actor)
    return {
        "ok": True,
        "operation": "add",
        "node": copy.deepcopy(node),
        "conflicts": conflicts,
        "self_critical": self_critical,
        "responsibility_decision_id": self_critical.get("responsibility_decision_id"),
        "qpy_control": _qpy_control_view(state),
        "neon_message": (
            f"NEON zapisał węzeł {node['id']} w regionie {node['region']}. "
            f"Geometria programu zmieniła się; konflikty: {len(conflicts)}; bramka samokrytyki: {self_critical.get('action_gate')}."
        ),
    }


def _edge_type_from_payload(payload):
    object_type = _object_type_from_payload(payload)
    raw_type = str((payload or {}).get("type") or "").strip()
    if raw_type in EDGE_TYPES:
        return raw_type, object_type
    if object_type in QPY_OBJECT_TO_EDGE_TYPE:
        return QPY_OBJECT_TO_EDGE_TYPE[object_type], object_type
    return raw_type or "decision_flow", object_type


def _update_edge(state, payload):
    actor = _actor_from_payload(payload)
    if actor is None:
        return {"ok": False, "error": "Krawędzie QPY może edytować tylko admin Marcus albo NEON."}
    qpy = state["qpy_spatial"]
    by_id = _node_by_id(qpy)
    edge_id = _clean_id(payload.get("id") or payload.get("edge_id") or payload.get("object_id"), "")
    edge = next((e for e in qpy.get("edges", []) if e.get("id") == edge_id), None)
    if edge is None:
        return {"ok": False, "error": f"Krawędź o id {edge_id} nie istnieje."}
    before = copy.deepcopy(edge)
    source = str(payload.get("from") or payload.get("source") or edge.get("from") or "")
    target = str(payload.get("to") or payload.get("target") or edge.get("to") or "")
    if source not in by_id or target not in by_id:
        return {"ok": False, "error": "Krawędź wymaga istniejących węzłów 'from' i 'to'."}
    edge_type, object_type = _edge_type_from_payload(payload)
    if edge_type not in EDGE_TYPES:
        return {"ok": False, "error": f"Nieznany typ krawędzi: {edge_type}."}
    edge["from"] = source
    edge["to"] = target
    edge["type"] = edge_type
    if "weight" in payload:
        edge["weight"] = _as_float(payload.get("weight"), edge.get("weight", 1.0))
    parameters = edge.get("parameters") if isinstance(edge.get("parameters"), dict) else {}
    parameters = dict(parameters)
    if isinstance(payload.get("parameters"), dict):
        parameters.update(payload["parameters"])
    if isinstance(payload.get("object_parameters"), dict):
        parameters.update(payload["object_parameters"])
    if object_type:
        parameters["qpy_object_type"] = object_type
        parameters.setdefault("qpy_control", True)
        edge["object_type"] = object_type
        edge["qpy_object"] = _qpy_object_metadata(object_type, {**payload, "parameters": parameters}, stage="Q-BRAIN CORE")
    edge["parameters"] = parameters
    waypoints = payload.get("waypoints") or (payload.get("geometry") or {}).get("waypoints")
    if isinstance(waypoints, list):
        edge.setdefault("geometry", {})["waypoints"] = [_position(p) for p in waypoints]
    if isinstance(payload.get("geometry"), dict) and "corridor_radius_m" in payload["geometry"]:
        edge.setdefault("geometry", {})["corridor_radius_m"] = _as_float(payload["geometry"].get("corridor_radius_m"), 180.0)
    edge["updated_at"] = _now_iso()
    qpy["updated_at"] = _now_iso()
    conflicts = detect_conflicts(state)
    edit_summary = {
        "operation": str(payload.get("operation") or "update"), "id": edge_id,
        "object_type": object_type, "before": before, "after": copy.deepcopy(edge),
    }
    self_critical = _self_critical_qpy_edit(state, edit_summary, conflicts, actor=actor)
    return {
        "ok": True,
        "operation": edit_summary["operation"],
        "edge": copy.deepcopy(edge),
        "conflicts": conflicts,
        "self_critical": self_critical,
        "responsibility_decision_id": self_critical.get("responsibility_decision_id"),
        "qpy_control": _qpy_control_view(state),
        "neon_message": f"NEON zaktualizował relację QPY {edge_id}; bramka samokrytyki: {self_critical.get('action_gate')}.",
    }


def add_edge(state, payload):
    ensure_qpy_state(state)
    if not isinstance(payload, dict):
        return {"ok": False, "error": "Ciało żądania musi być obiektem JSON."}
    if str(payload.get("operation") or "add") in ("update", "move", "set_parameters"):
        return _update_edge(state, payload)
    actor = _actor_from_payload(payload)
    if actor is None:
        return {"ok": False, "error": "Krawędzie QPY może dodawać tylko admin Marcus albo NEON."}
    qpy = state["qpy_spatial"]
    by_id = _node_by_id(qpy)
    source = str(payload.get("from") or payload.get("source") or "")
    target = str(payload.get("to") or payload.get("target") or "")
    if source not in by_id or target not in by_id:
        return {"ok": False, "error": "Krawędź wymaga istniejących węzłów 'from' i 'to'."}
    edge_type, object_type = _edge_type_from_payload(payload)
    if edge_type not in EDGE_TYPES:
        return {"ok": False, "error": f"Nieznany typ krawędzi: {edge_type}."}
    edge_id = _clean_id(payload.get("id") or payload.get("edge_id"), f"qpy_edge_{len(qpy.get('edges', [])) + 1}")
    if any(edge.get("id") == edge_id for edge in qpy.get("edges", [])):
        return {"ok": False, "error": f"Krawędź o id {edge_id} już istnieje."}
    program_id = _clean_id(payload.get("program_id") or by_id[source].get("program_id"), "admin_program")
    waypoints = payload.get("waypoints") or payload.get("geometry", {}).get("waypoints", [])
    if not isinstance(waypoints, list):
        waypoints = []
    parameters = payload.get("parameters") if isinstance(payload.get("parameters"), dict) else {}
    parameters = dict(parameters)
    if isinstance(payload.get("object_parameters"), dict):
        parameters.update(payload["object_parameters"])
    if object_type:
        parameters["qpy_object_type"] = object_type
        parameters.setdefault("qpy_control", True)
    edge = _edge(
        edge_id,
        program_id,
        source,
        target,
        edge_type,
        _as_float(payload.get("weight"), 1.0),
        waypoints,
        parameters,
    )
    if object_type:
        edge["object_type"] = object_type
        edge["qpy_object"] = _qpy_object_metadata(object_type, {**payload, "parameters": parameters}, stage="Q-BRAIN CORE")
    qpy["edges"].append(edge)
    qpy["updated_at"] = _now_iso()
    conflicts = detect_conflicts(state)
    edit_summary = {
        "operation": "add", "id": edge_id, "object_type": object_type,
        "edge": {"from": source, "to": target, "type": edge_type, "weight": edge.get("weight")},
    }
    self_critical = _self_critical_qpy_edit(state, edit_summary, conflicts, actor=actor)
    return {
        "ok": True,
        "operation": "add",
        "edge": copy.deepcopy(edge),
        "conflicts": conflicts,
        "self_critical": self_critical,
        "responsibility_decision_id": self_critical.get("responsibility_decision_id"),
        "qpy_control": _qpy_control_view(state),
        "neon_message": f"NEON połączył {source} -> {target}. Konflikty programu: {len(conflicts)}; bramka samokrytyki: {self_critical.get('action_gate')}.",
    }


def conflicts_view(state):
    ensure_qpy_state(state)
    conflicts = detect_conflicts(state)
    return {
        "ok": True,
        "model": "QPY SPATIAL",
        "generation": state.get("generation"),
        "conflict_count": len(conflicts),
        "conflicts": conflicts,
        "qpy_object_table": copy.deepcopy(QPY_OBJECT_TABLE),
        "qpy_control": _qpy_control_view(state),
        "self_critique": {
            "summary": (
                "NEON sprawdził przecięcia pól, cykle decyzyjne, obiekty sterujące Q-BRAIN i reguły bezpieczeństwa. "
                "Konflikty bezpieczeństwa są rozstrzygane na korzyść pól ochronnych."
            ),
            "errors": len([c for c in conflicts if c.get("severity") == "error"]),
            "warnings": len([c for c in conflicts if c.get("severity") == "warning"]),
            "infos": len([c for c in conflicts if c.get("severity") == "info"]),
            "action_gate": "block_action" if any(c.get("severity") == "error" for c in conflicts) else (
                "allow_with_caution" if conflicts else "allow_action"),
        },
    }


def qpy_status_text(state):
    ensure_qpy_state(state)
    qpy = state["qpy_spatial"]
    conflicts = detect_conflicts(state)
    programs = ", ".join(p.get("name", p.get("id", "")) for p in qpy.get("programs", []))
    return (
        f"QPY SPATIAL działa w pokoleniu {state.get('generation')}: "
        f"{len(qpy.get('programs', []))} programów, {len(qpy.get('nodes', []))} węzłów, "
        f"{len(qpy.get('edges', []))} krawędzi. Programy: {programs}. "
        f"Konflikty pól: {len(conflicts)}. Czas węzłów pochodzi z Q-BRAIN 4D "
        f"(czas jako zmienna obliczeniowa)."
    )
