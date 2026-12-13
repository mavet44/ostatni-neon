#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Silnik atto Q-BRAIN 4D: kod NEON-a i Meta Universum w atto-czasie.

Wiktor wybrał atto jako drugi czas systemu. Makro-czas (1/30 s, dzień/noc,
pokolenie = 1 dzień) prezentuje wynik graczowi. Obliczenia idą w atto:
każde działanie/funkcja ma znacznik atto, a silnik nie wykonuje pustych
kroków — przeskakuje bezpośrednio do następnego zdarzenia (event-driven),
wykonuje pełną funkcję i aktualizuje stan makro.

Algorytmy NEON-a w atto: cykl Q-BRAIN (wejście -> core -> retrospekcja ->
prospekcja -> self-critical -> działanie), ewolucja gatunków, łańcuchy
emergentne, karma, sejsmika i pogoda. Universum w atto: wyspy, regiony,
portale, migracje i handel. Atto jest parametrem symulacji, nie
rzeczywistymi obliczeniami attosekundowymi.
"""

from __future__ import annotations

import copy
import hashlib
import json

from ..core.coordinate_system import (
    ATTO_STATUS,
    ATTO_TICKS_PER_GENERATION,
    ATTO_TICKS_PER_SECOND,
    DAY_SECONDS,
    clamp_value as _clamp,
    generation_to_atto,
    round_value as _round,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state
from .temporal_state import DualClock, EventQueue

QBRAIN_STAGE_ORDER = [
    "WEJŚCIE INFORMACYJNE",
    "Q-BRAIN CORE",
    "RETROSPEKCJA",
    "PROSPEKCJA",
    "SELF-CRITICAL ENGINE",
    "WYNIK / DZIAŁANIE",
]

NEON_ALGORITHM_EVENTS = [
    {"kind": "qbrain_cycle", "action": "Q-BRAIN canonical cycle", "period_seconds": DAY_SECONDS, "priority": 10},
    {"kind": "species_evolution", "action": "ewolucja gatunków (projekcja/decyzja NEON-a)", "period_seconds": DAY_SECONDS, "priority": 20},
    {"kind": "emergent_evaluation", "action": "ewaluacja łańcuchów emergentnych", "period_seconds": 6 * 3600, "priority": 30},
    {"kind": "karma_evaluation", "action": "karma i konsekwencje czynów", "period_seconds": 3600, "priority": 40},
    {"kind": "seismic_check", "action": "sejsmika i pola ochronne", "period_seconds": 3600, "priority": 50},
    {"kind": "weather_update", "action": "pogoda i temperatura regionów", "period_seconds": 3600, "priority": 60},
]

UNIVERSE_EVENTS = [
    {"kind": "region_drift", "action": "dryf poziomów regionów", "period_seconds": 2 * 3600, "priority": 70},
    {"kind": "portal_check", "action": "portale NEON-a i izolacja wysp", "period_seconds": 3 * 3600, "priority": 80},
    {"kind": "trade_update", "action": "handel, ceny i rzadkość zasobów", "period_seconds": 4 * 3600, "priority": 90},
    {"kind": "migration_check", "action": "migracje stworzeń między wyspami", "period_seconds": DAY_SECONDS, "priority": 100},
]


def _state_hash(sim):
    raw = json.dumps(sim, ensure_ascii=False, sort_keys=True, separators=(",", ":"))
    return hashlib.sha256(raw.encode("utf-8")).hexdigest()


def _initial_universe_sim(state):
    regions = {}
    for region in state.get("regions", []):
        if not isinstance(region, dict):
            continue
        name = region.get("region")
        regions[name] = {
            "neon_level": int(region.get("neon_level", 0)),
            "magic_level": int(region.get("magic_level", 0)),
            "danger": int(region.get("danger", 0)),
            "vegetation": int(region.get("vegetation", 0)),
            "seismic_activity": int(region.get("seismic_activity", 0)),
            "island": region.get("island"),
            "weather": "Clear",
            "trade_index": 1.0,
            "migration_pressure": 0.0,
        }
    species = {}
    for item in state.get("species", []):
        if isinstance(item, dict):
            species[item.get("name")] = {
                "fitness": float(item.get("fitness", 1.0)),
                "traits": list(item.get("traits", [])),
                "region_pressure": 0.0,
            }
    portals = {}
    for portal in state.get("portals", []):
        if isinstance(portal, dict):
            portals[portal.get("name")] = {"open": bool(portal.get("open", True))}
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    chains = {
        c.get("id"): {"rule_id": c.get("rule_id"), "intensity": float(c.get("intensity", 0.0)), "age_hours": 0}
        for c in emergent.get("active_chains", []) if isinstance(c, dict)
    }
    players = {}
    for name, record in (state.get("players") or {}).items():
        if isinstance(record, dict):
            players[name] = {"morality": float(record.get("morality", 0.0)), "karma": float(record.get("karma", 0.0))}
    return {
        "generation": int(state.get("generation", 0)),
        "regions": regions,
        "species": species,
        "portals": portals,
        "chains": chains,
        "players": players,
        "events_executed": [],
        "qbrain_cycles": 0,
        "evolutions": 0,
        "seismic_checks": 0,
        "weather_updates": 0,
        "trade_updates": 0,
        "migrations": 0,
    }


def _apply_universe_event(sim, event):
    kind = event.kind
    payload = event.payload or {}
    hour = int(payload.get("hour", 0))
    sim["events_executed"].append({"kind": kind, "hour": hour, "atto": int(event.atto)})
    if kind == "qbrain_cycle":
        sim["qbrain_cycles"] += 1
        metrics = calculate_metrics(
            [{"name": name, "fitness": data["fitness"], "traits": data["traits"]} for name, data in sim["species"].items()],
            [{"region": name, **{k: data[k] for k in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")}} for name, data in sim["regions"].items()],
        )
        sim["last_qbrain_risk"] = metrics.get("risk")
        return {"qbrain_cycles": sim["qbrain_cycles"], "risk": metrics.get("risk")}
    if kind == "species_evolution":
        sim["evolutions"] += 1
        for name, data in sim["species"].items():
            # Deterministyczna ewolucja dnia: fitness dryfuje ku średniej
            # regionów; pełna decyzja ewolucji należy do cyklu Q-BRAIN.
            avg_vegetation = sum(r["vegetation"] for r in sim["regions"].values()) / max(1, len(sim["regions"]))
            data["fitness"] = _round(_clamp(data["fitness"] + (avg_vegetation - 5.0) * 0.002, 0.2, 2.0))
        return {"evolutions": sim["evolutions"]}
    if kind == "emergent_evaluation":
        for chain in sim["chains"].values():
            chain["age_hours"] += 6
            chain["intensity"] = _round(_clamp(chain["intensity"] * 0.82 + 0.08, 0.0, 1.0))
        sim["chains"] = {k: v for k, v in sim["chains"].items() if v["intensity"] >= 0.22}
        return {"active_chains": len(sim["chains"])}
    if kind == "karma_evaluation":
        for player in sim["players"].values():
            player["karma"] = _round(_clamp(player["karma"] * 0.98 + player["morality"] * 0.001, -100.0, 100.0))
        return {"players": len(sim["players"])}
    if kind == "seismic_check":
        sim["seismic_checks"] += 1
        for name, region in sim["regions"].items():
            if name in ("BielskoBiala", "Wroclaw"):
                region["seismic_activity"] = 0
            elif region["seismic_activity"] > 0:
                region["seismic_activity"] = int(_clamp(region["seismic_activity"] + (1 if (hour + len(name)) % 5 == 0 else 0), 0, 10))
        return {"seismic_checks": sim["seismic_checks"]}
    if kind == "weather_update":
        sim["weather_updates"] += 1
        for region in sim["regions"].values():
            region["weather"] = "NeonStorm" if region["magic_level"] >= 7 and hour % 6 == 0 else ("Rain" if region["vegetation"] >= 5 else "Clear")
        return {"weather_updates": sim["weather_updates"]}
    if kind == "region_drift":
        for region in sim["regions"].values():
            if region["weather"] == "Rain":
                region["vegetation"] = int(_clamp(region["vegetation"] + 1, 0, 10))
            if region["danger"] > 0 and hour % 12 == 0:
                region["danger"] = int(_clamp(region["danger"] - 1, 0, 10))
        return {"regions": len(sim["regions"])}
    if kind == "portal_check":
        return {"portals_open": sum(1 for p in sim["portals"].values() if p["open"])}
    if kind == "trade_update":
        sim["trade_updates"] += 1
        for region in sim["regions"].values():
            scarcity = _clamp(1.0 - region["vegetation"] / 10.0, 0.0, 1.0)
            region["trade_index"] = _round(_clamp(0.85 + scarcity * 0.4 + region["danger"] * 0.01, 0.5, 1.8))
        return {"trade_updates": sim["trade_updates"]}
    if kind == "migration_check":
        sim["migrations"] += 1
        for data in sim["species"].values():
            data["region_pressure"] = _round(_clamp(data["region_pressure"] + 0.05, 0.0, 1.0))
        return {"migrations": sim["migrations"]}
    return {"ignored": kind}


class AttoEngine:
    """Silnik atto: kolejka zdarzeń, przeskoki i harmonogram NEON/universum."""

    def __init__(self, state=None, generation=None, seconds_of_day=0.0):
        self.state = state
        gen = int(generation if generation is not None else (state or {}).get("generation", 0))
        self.clock = DualClock(generation=gen, seconds_of_day=seconds_of_day,
                               timestamp=(state or {}).get("updated_at") if isinstance(state, dict) else None)
        self.queue = self.clock.queue

    def schedule_qbrain_cycle(self, start_atto=None, stage_handlers=None):
        """Harmonogram kanonicznego cyklu Q-BRAIN jako zdarzeń atto."""
        start = int(start_atto if start_atto is not None else self.queue.current_atto)
        events = []
        for index, stage in enumerate(QBRAIN_STAGE_ORDER):
            event = self.queue.schedule(
                start + index * 1000, "qbrain_stage",
                payload={"stage": stage, "stage_index": index},
                priority=10 + index, action=stage)
            events.append(event.as_dict())
        return {"ok": True, "stages": QBRAIN_STAGE_ORDER, "events": events, "atto_status": ATTO_STATUS}

    def run_qbrain_cycle(self, stage_handler, start_atto=None):
        """Wykonuje etapy cyklu Q-BRAIN w atto (przeskoki do funkcji etapów)."""
        self.schedule_qbrain_cycle(start_atto=start_atto)
        results = {}

        def handler(event):
            stage = event.payload.get("stage")
            result = stage_handler(stage, event)
            results[stage] = result
            return {"stage": stage, "status": (result or {}).get("status", "ok") if isinstance(result, dict) else "ok"}

        report = self.queue.run_atto(handler=handler)
        return {"ok": True, "stage_results": results, "atto_report": report, "dual_clock": self.clock.now()}

    def schedule_neon_algorithms(self, horizon_days=1, input_signals=None):
        """Harmonogram algorytmów NEON-a i universum na horyzont dni."""
        generation = self.clock.generation
        events = []
        definitions = NEON_ALGORITHM_EVENTS + UNIVERSE_EVENTS
        for day in range(int(horizon_days)):
            base_second = day * DAY_SECONDS
            for definition in definitions:
                period = float(definition["period_seconds"])
                second = 0.0
                while second < DAY_SECONDS:
                    atto = generation_to_atto(generation + day, second)
                    event = self.queue.schedule(
                        atto, definition["kind"],
                        payload={"hour": int(second // 3600), "day_offset": day, "action": definition["action"]},
                        priority=definition["priority"], action=definition["action"])
                    events.append(event.as_dict())
                    second += period
        if isinstance(input_signals, dict):
            deed = input_signals.get("deed") or input_signals.get("player_deed")
            if deed:
                event = self.queue.schedule(
                    generation_to_atto(generation, 60), "karma_evaluation",
                    payload={"hour": 0, "deed": copy.deepcopy(deed), "action": "karma po czynie gracza"},
                    priority=5, action="karma po czynie gracza")
                events.append(event.as_dict())
        return {
            "ok": True,
            "horizon_days": int(horizon_days),
            "event_count": len(events),
            "events": events,
            "neon_algorithms": copy.deepcopy(NEON_ALGORITHM_EVENTS),
            "universe_algorithms": copy.deepcopy(UNIVERSE_EVENTS),
            "atto_status": ATTO_STATUS,
        }

    def run_universe_day(self, state=None, mode="atto", horizon_days=1):
        """Pełny dzień universum: krok-po-kroku vs atto (identyczny wynik)."""
        state = state if state is not None else self.state
        if state is None:
            raise ValueError("AttoEngine.run_universe_day wymaga stanu świata")
        ensure_qbrain_state(state)
        sim = _initial_universe_sim(state)
        generation = int(state.get("generation", 0))
        queue = EventQueue(start_atto=generation_to_atto(generation))
        definitions = NEON_ALGORITHM_EVENTS + UNIVERSE_EVENTS
        total_seconds = int(DAY_SECONDS * int(horizon_days))
        for day in range(int(horizon_days)):
            for definition in definitions:
                period = int(definition["period_seconds"])
                for second in range(0, int(DAY_SECONDS), period):
                    atto = generation_to_atto(generation + day, second)
                    queue.schedule(
                        atto, definition["kind"],
                        payload={"hour": second // 3600, "day_offset": day, "macro_second": day * int(DAY_SECONDS) + second},
                        priority=definition["priority"], action=definition["action"])

        def handler(event):
            return _apply_universe_event(sim, event)

        if mode == "step_by_step":
            report = queue.run_step_by_step(
                handler=handler,
                until_atto=generation_to_atto(generation + int(horizon_days)),
                step_atto=ATTO_TICKS_PER_SECOND)
        else:
            report = queue.run_atto(
                handler=handler,
                until_atto=generation_to_atto(generation + int(horizon_days)))
        return {
            "ok": True,
            "mode": mode,
            "horizon_days": int(horizon_days),
            "macro_seconds": total_seconds,
            "macro_frames": int(total_seconds * 30),
            "final_state": sim,
            "final_state_hash": _state_hash(sim),
            "atto_report": report,
            "executed_steps": report["stats"]["executed_steps"],
            "executed_events": report["stats"]["executed_events"],
            "skipped_steps": report["stats"]["skipped_steps"],
            "atto_status": ATTO_STATUS,
            "note": "Makro-czas prezentuje wynik; obliczenia universum idą zdarzeniami atto.",
        }

    def run_neon_algorithms(self, state, mode="atto", horizon_days=1, input_signals=None):
        """Uruchamia harmonogram NEON/universum na kopii symulacji dnia."""
        schedule = self.schedule_neon_algorithms(horizon_days=horizon_days, input_signals=input_signals)
        day = self.run_universe_day(state=state, mode=mode, horizon_days=horizon_days)
        return {"ok": True, "schedule": schedule, "universe_day": day, "dual_clock": self.clock.now()}


def run_universe_day(state, mode="atto", horizon_days=1):
    return AttoEngine(state=state).run_universe_day(state=state, mode=mode, horizon_days=horizon_days)


def compare_universe_day_modes(state, horizon_days=1):
    """Porównanie dnia universum: krok-po-kroku vs atto (wynik identyczny)."""
    step = run_universe_day(copy.deepcopy(state), mode="step_by_step", horizon_days=horizon_days)
    atto = run_universe_day(copy.deepcopy(state), mode="atto", horizon_days=horizon_days)
    identical = step["final_state_hash"] == atto["final_state_hash"]
    return {
        "ok": True,
        "identical_result": identical,
        "step_by_step": {
            "executed_steps": step["executed_steps"],
            "executed_events": step["executed_events"],
            "final_state_hash": step["final_state_hash"],
        },
        "atto": {
            "executed_steps": atto["executed_steps"],
            "executed_events": atto["executed_events"],
            "skipped_steps": atto["skipped_steps"],
            "final_state_hash": atto["final_state_hash"],
        },
        "step_reduction_ratio": _round(step["executed_steps"] / max(1, atto["executed_steps"]), 3),
        "note": "Wynik końcowy jest identyczny; atto wykonuje tylko zdarzenia/działania, pomijając puste kroki makro.",
    }


__all__ = [
    "QBRAIN_STAGE_ORDER", "NEON_ALGORITHM_EVENTS", "UNIVERSE_EVENTS",
    "AttoEngine", "run_universe_day", "compare_universe_day_modes",
]
