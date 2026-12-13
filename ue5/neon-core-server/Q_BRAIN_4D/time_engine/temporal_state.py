#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Stan czasowy Q-BRAIN 4D: oś czasu świata w zmiennej obliczeniowej t.

Czas ma tu formalną definicję (zasada fundamentalna): ``t`` jest indeksem
stanu świata — pokoleniem NEON-a powiązanym ze znacznikiem czasu
rzeczywistego. Oś czasu porządkuje snapshoty przestrzeni 3D, wpisy
historyczne i zdarzenia czynów. Pierścień retrospektywny (geometry/rings.py)
czyta tę oś wstecz; pierścień prospektywny dokłada scenariusze przyszłości
jako osobne, oznaczone epistemicznie wpisy projekcji — nigdy jako fakty.
"""

from __future__ import annotations

import copy
import heapq
from dataclasses import dataclass, field
from datetime import datetime

from ..core.coordinate_system import (
    ATTO_SLOTS_PER_GENERATION,
    ATTO_STATUS,
    ATTO_TICKS_PER_GENERATION,
    ATTO_TICKS_PER_MACRO_FRAME,
    ATTO_TICKS_PER_SECOND,
    DAY_SECONDS,
    MACRO_FRAME_SECONDS,
    MACRO_FPS,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_VERSION,
    TIMELINE_MAX_ENTRIES,
    TimeStepParameters,
    atto_to_macro_seconds,
    clamp_value as _clamp,
    game_scale,
    game_time_to_t,
    generation_to_atto,
    macro_seconds_to_atto,
    macro_seconds_to_frames,
    merge_contract as _contract,
    round_value as _round,
    timestamp_date as _timestamp_date,
)
from ..core.state_engine import _sort_timeline, ensure_qbrain_state


def current_t(state):
    """Bieżący indeks stanu t (pokolenie + czas rzeczywisty)."""
    return {
        "generation": int(state.get("generation", 0)),
        "timestamp": state.get("updated_at"),
        "date": _timestamp_date(state.get("updated_at")),
        "definition": "t jest indeksem stanu świata (zmienna obliczeniowa)",
    }


@dataclass(order=True)
class AttoEvent:
    """Zdarzenie atto: znacznik mikro-czasu + pełna funkcja do wykonania."""

    atto: int
    priority: int = 50
    seq: int = 0
    kind: str = field(default="event", compare=False)
    action: str = field(default="", compare=False)
    payload: dict = field(default_factory=dict, compare=False)

    def as_dict(self):
        return {
            "atto": int(self.atto),
            "macro_seconds": atto_to_macro_seconds(self.atto),
            "macro_frame": macro_seconds_to_frames(atto_to_macro_seconds(self.atto)),
            "priority": int(self.priority),
            "seq": int(self.seq),
            "kind": self.kind,
            "action": self.action or self.kind,
            "payload": copy.deepcopy(self.payload),
        }


class EventQueue:
    """Kolejka zdarzeń atto z przeskakiwaniem pustych kroków.

    Tryb ``atto`` skacze bezpośrednio do następnego znacznika zdarzenia i
    wykonuje pełną funkcję handlera. Tryb ``step_by_step`` iteruje kroki o
    zadanej rozdzielczości i wykonuje te same zdarzenia w tej samej
    kolejności — wynik jest identyczny, zmienia się tylko liczba kroków.
    """

    def __init__(self, start_atto=0):
        self.start_atto = int(start_atto)
        self.current_atto = int(start_atto)
        self._heap = []
        self._seq = 0
        self.executed = []
        self.stats = {
            "scheduled_events": 0,
            "executed_events": 0,
            "executed_steps": 0,
            "skipped_steps": 0,
            "jumps": 0,
            "mode": None,
        }

    def schedule(self, atto, kind, payload=None, priority=50, action=None):
        event = AttoEvent(
            atto=int(atto), priority=int(priority), seq=self._seq,
            kind=str(kind), action=str(action or kind),
            payload=copy.deepcopy(payload or {}))
        self._seq += 1
        heapq.heappush(self._heap, event)
        self.stats["scheduled_events"] += 1
        return event

    def schedule_in_macro_seconds(self, seconds, kind, payload=None, priority=50, action=None):
        return self.schedule(
            self.current_atto + macro_seconds_to_atto(seconds), kind,
            payload=payload, priority=priority, action=action)

    def peek(self):
        return self._heap[0] if self._heap else None

    def __len__(self):
        return len(self._heap)

    def _execute(self, event, handler):
        self.current_atto = max(self.current_atto, int(event.atto))
        result = handler(event) if handler else None
        record = event.as_dict()
        record["result"] = copy.deepcopy(result) if isinstance(result, (dict, list, str, int, float, bool)) or result is None else str(result)
        self.executed.append(record)
        self.stats["executed_events"] += 1
        return record

    def run_atto(self, handler=None, until_atto=None):
        """Przeskakuje do kolejnych zdarzeń; nie wykonuje pustych kroków."""
        self.stats["mode"] = "atto"
        while self._heap:
            event = self._heap[0]
            if until_atto is not None and int(event.atto) > int(until_atto):
                break
            heapq.heappop(self._heap)
            if int(event.atto) > self.current_atto:
                self.stats["jumps"] += 1
                self.stats["skipped_steps"] += max(0, int(event.atto) - int(self.current_atto) - 1)
            self._execute(event, handler)
            self.stats["executed_steps"] += 1
        if until_atto is not None:
            self.current_atto = max(self.current_atto, int(until_atto))
        return self.report()

    def run_step_by_step(self, handler=None, until_atto=None, step_atto=None):
        """Wykonuje krok po kroku o rozdzielczości step_atto (baseline)."""
        self.stats["mode"] = "step_by_step"
        step = int(step_atto or ATTO_TICKS_PER_MACRO_FRAME)
        step = max(1, step)
        end = int(until_atto) if until_atto is not None else (max((e.atto for e in self._heap), default=self.current_atto))
        tick = int(self.current_atto)
        while tick <= end:
            self.stats["executed_steps"] += 1
            while self._heap and int(self._heap[0].atto) <= tick:
                event = heapq.heappop(self._heap)
                self._execute(event, handler)
            tick += step
        self.current_atto = max(self.current_atto, end)
        return self.report()

    def report(self):
        return {
            "ok": True,
            "current_atto": int(self.current_atto),
            "current_macro_seconds": atto_to_macro_seconds(self.current_atto),
            "remaining_events": len(self._heap),
            "executed": copy.deepcopy(self.executed),
            "stats": copy.deepcopy(self.stats),
            "atto_status": ATTO_STATUS,
        }


class DualClock:
    """Dwa czasy Q-BRAIN: makro (gra/prezentacja) i atto (wykonanie kodu)."""

    def __init__(self, generation=0, seconds_of_day=0.0, timestamp=None):
        self.generation = int(generation)
        self.seconds_of_day = float(_clamp(float(seconds_of_day), 0.0, DAY_SECONDS))
        self.timestamp = timestamp
        self.queue = EventQueue(start_atto=generation_to_atto(self.generation, self.seconds_of_day))

    @property
    def atto(self):
        return int(self.queue.current_atto)

    @property
    def macro_seconds_total(self):
        return self.generation * DAY_SECONDS + self.seconds_of_day

    def now(self):
        t = game_time_to_t(self.generation, self.seconds_of_day)
        return {
            "macro": {
                "generation": self.generation,
                "seconds_of_day": _round(self.seconds_of_day, 6),
                "hours_of_day": _round(self.seconds_of_day / 3600.0, 6),
                "frame": macro_seconds_to_frames(self.seconds_of_day),
                "fps": MACRO_FPS,
                "frame_seconds": _round(MACRO_FRAME_SECONDS, 9),
                "timestamp": self.timestamp,
                "is_night": self.seconds_of_day < 6 * 3600 or self.seconds_of_day >= 20 * 3600,
            },
            "atto": {
                "atto": self.atto,
                "ticks_per_macro_frame": ATTO_TICKS_PER_MACRO_FRAME,
                "ticks_per_second": ATTO_TICKS_PER_SECOND,
                "ticks_per_generation": ATTO_TICKS_PER_GENERATION,
                "slots_per_generation": ATTO_SLOTS_PER_GENERATION,
                "next_event": self.queue.peek().as_dict() if self.queue.peek() else None,
                "status": ATTO_STATUS,
            },
            "t": t,
        }

    def advance_macro(self, seconds):
        total = self.macro_seconds_total + float(seconds)
        self.generation = int(total // DAY_SECONDS)
        self.seconds_of_day = total - self.generation * DAY_SECONDS
        target_atto = generation_to_atto(self.generation, self.seconds_of_day)
        self.queue.current_atto = max(self.queue.current_atto, target_atto)
        return self.now()

    def jump_to_atto(self, atto):
        self.queue.current_atto = max(self.queue.current_atto, int(atto))
        total_seconds = atto_to_macro_seconds(self.queue.current_atto)
        self.generation = int(total_seconds // DAY_SECONDS)
        self.seconds_of_day = total_seconds - self.generation * DAY_SECONDS
        return self.now()

    def schedule_event(self, kind, at_macro_seconds=None, atto=None, payload=None, priority=50, action=None):
        if atto is None:
            atto = generation_to_atto(self.generation, float(at_macro_seconds or 0.0))
        return self.queue.schedule(atto, kind, payload=payload, priority=priority, action=action)

    def run(self, handler=None, mode="atto", until_atto=None, step_atto=None):
        if mode == "step_by_step":
            report = self.queue.run_step_by_step(handler=handler, until_atto=until_atto, step_atto=step_atto)
        else:
            report = self.queue.run_atto(handler=handler, until_atto=until_atto)
        self.jump_to_atto(self.queue.current_atto)
        report["dual_clock"] = self.now()
        return report


def dual_clock_context(state, payload=None, contract=None):
    """Kontekst dwóch czasów dla stanu świata: makro z zegara, atto z pokolenia."""
    payload = payload if isinstance(payload, dict) else {}
    supplied = payload.get("time") if isinstance(payload.get("time"), dict) else {}
    timestamp = supplied.get("timestamp") or payload.get("timestamp") or state.get("updated_at")
    parsed = None
    if isinstance(timestamp, str) and timestamp:
        try:
            parsed = datetime.fromisoformat(timestamp.replace("Z", "+00:00"))
        except ValueError:
            parsed = None
    if parsed is None:
        parsed = datetime.now().astimezone()
    seconds = parsed.hour * 3600 + parsed.minute * 60 + parsed.second + parsed.microsecond / 1_000_000.0
    clock = DualClock(generation=int(state.get("generation", 0)), seconds_of_day=seconds, timestamp=parsed.isoformat(timespec="seconds"))
    context = clock.now()
    context["game_scale"] = game_scale()
    context["atto_markers"] = atto_markers(state, contract=contract)
    return context


def atto_markers(state, contract=None):
    """Znaczniki atto osi czasu: snapshoty, czyny i decyzje jako zdarzenia."""
    ensure_qbrain_state(state, contract=contract)
    markers = []
    for entry in _sort_timeline(state["qbrain"].get("timeline", [])):
        generation = int((entry.get("t") or {}).get("generation", 0) or 0)
        kind = entry.get("kind") or "timeline_entry"
        offset_slots = {"snapshot": 0, "deed_event": 128, "historical_log": 64}.get(kind, 32)
        atto = generation_to_atto(generation) + int(offset_slots * (ATTO_TICKS_PER_GENERATION / ATTO_SLOTS_PER_GENERATION))
        markers.append({
            "atto": int(atto),
            "generation": generation,
            "kind": kind,
            "label": entry.get("reason") or entry.get("event") or entry.get("deed") or kind,
            "timestamp": (entry.get("t") or {}).get("timestamp"),
            "epistemic_status": entry.get("epistemic_status", "observed_fact"),
        })
    markers.sort(key=lambda item: item["atto"])
    return markers


def replay_history_atto(state, handler=None, contract=None):
    """Odtwarza historię po znacznikach atto, przeskakując puste pokolenia."""
    markers = atto_markers(state, contract=contract)
    queue = EventQueue(start_atto=markers[0]["atto"] if markers else generation_to_atto(int(state.get("generation", 0))))
    for marker in markers:
        queue.schedule(marker["atto"], marker["kind"], payload=marker, priority=50, action=f"replay:{marker['kind']}")
    replayed = []

    def _handler(event):
        replayed.append(event.as_dict())
        return handler(event) if handler else {"replayed": event.kind}

    report = queue.run_atto(handler=_handler)
    return {
        "ok": True,
        "markers": markers,
        "marker_count": len(markers),
        "replayed": replayed,
        "stats": report["stats"],
        "note": "Retrospekcja odtwarza historię po znacznikach atto; puste przedziały t są przeskakiwane.",
    }


def timeline_entries(state, kind=None, limit=None, contract=None):
    """Wpisy osi czasu, opcjonalnie filtrowane po rodzaju."""
    ensure_qbrain_state(state, contract=contract)
    entries = _sort_timeline(state["qbrain"].get("timeline", []))
    if kind:
        entries = [e for e in entries if e.get("kind") == kind]
    if limit is not None:
        try:
            limit = int(limit)
        except (TypeError, ValueError):
            limit = 80
        entries = entries[-int(_clamp(limit, 1, TIMELINE_MAX_ENTRIES)):]
    return copy.deepcopy(entries)


def complete_snapshots(state, contract=None):
    return [
        e for e in timeline_entries(state, contract=contract)
        if e.get("kind") == "snapshot" and e.get("complete")
    ]


def snapshot_at_generation(state, generation, contract=None):
    """Ostatni kompletny snapshot dla danego pokolenia (lub None)."""
    found = None
    for entry in complete_snapshots(state, contract=contract):
        if int(entry.get("t", {}).get("generation", -1)) == int(generation):
            found = entry
    return copy.deepcopy(found) if found else None


def latest_snapshot(state, contract=None):
    snapshots = complete_snapshots(state, contract=contract)
    return copy.deepcopy(snapshots[-1]) if snapshots else None


def entries_between_generations(state, generation_from, generation_to, contract=None):
    entries = []
    for entry in timeline_entries(state, contract=contract):
        generation = entry.get("t", {}).get("generation")
        try:
            generation = int(generation)
        except (TypeError, ValueError):
            continue
        if int(generation_from) <= generation <= int(generation_to):
            entries.append(entry)
    return entries


def timeline_span(state, contract=None):
    entries = timeline_entries(state, contract=contract)
    generations = []
    for entry in entries:
        try:
            generations.append(int(entry.get("t", {}).get("generation")))
        except (TypeError, ValueError):
            continue
    snapshots = [e for e in entries if e.get("kind") == "snapshot" and e.get("complete")]
    return {
        "entry_count": len(entries),
        "complete_snapshot_count": len(snapshots),
        "generation_min": min(generations) if generations else None,
        "generation_max": max(generations) if generations else None,
        "current_generation": int(state.get("generation", 0)),
        "kinds": sorted({e.get("kind") for e in entries if e.get("kind")}),
    }


def timeline_view(state, limit=80, contract=None):
    """Widok osi czasu dla API i HUD admina (zgodność z GET /qbrain/timeline)."""
    ensure_qbrain_state(state, contract=contract)
    try:
        limit = int(limit)
    except (TypeError, ValueError):
        limit = 80
    limit = _clamp(limit, 1, TIMELINE_MAX_ENTRIES)
    timeline = _sort_timeline(state["qbrain"].get("timeline", []))
    snapshots = [e for e in timeline if e.get("kind") == "snapshot" and e.get("complete")]
    return {
        "ok": True,
        "model": MODEL_NAME,
        "version": MODEL_VERSION,
        "definition": MODEL_DEFINITION,
        "coordinate_model": copy.deepcopy(state["qbrain"]["coordinate_model"]),
        "current_t": current_t(state),
        "dual_clock": dual_clock_context(state, contract=contract),
        "game_scale": game_scale(),
        "timeline_count": len(timeline),
        "complete_snapshot_count": len(snapshots),
        "timeline": copy.deepcopy(timeline[-limit:]),
        "interpretation": (
            "Oś czasu porządkuje stany przestrzeni 3D według zmiennej obliczeniowej t. "
            "Nie jest dowodem na dodatkowy fizyczny wymiar przestrzenny."
        ),
    }


def time_context(state, payload=None, contract=None):
    """Kontekst czasu dla QPY i pierścieni: t, pora doby, horyzont, kroki dt."""
    payload = payload if isinstance(payload, dict) else {}
    supplied = payload.get("time") if isinstance(payload.get("time"), dict) else {}
    timestamp = supplied.get("timestamp") or payload.get("timestamp") or state.get("updated_at")
    parsed = None
    if isinstance(timestamp, str) and timestamp:
        try:
            parsed = datetime.fromisoformat(timestamp.replace("Z", "+00:00"))
        except ValueError:
            parsed = None
    if parsed is None:
        parsed = datetime.now().astimezone()
    horizon = supplied.get("projection_horizon_generations", payload.get("projection_horizon_generations", 5))
    steps = TimeStepParameters(
        dt_generations=float(supplied.get("dt_generations", payload.get("dt_generations", 1.0)) or 1.0),
        substeps=int(supplied.get("substeps", payload.get("substeps", 1)) or 1),
        horizon_generations=int(horizon or 5),
    )
    qbrain = state.get("qbrain") if isinstance(state.get("qbrain"), dict) else {}
    return {
        "model": MODEL_NAME,
        "time_is_computational_variable": True,
        "t": current_t(state),
        "generation": int(state.get("generation", 0)),
        "timestamp": parsed.isoformat(timespec="seconds"),
        "hour": _round(parsed.hour + parsed.minute / 60.0 + parsed.second / 3600.0),
        "is_night": parsed.hour < 6 or parsed.hour >= 20,
        "projection_horizon_generations": steps.horizon_generations,
        "time_steps": steps.as_dict(),
        "dual_clock": dual_clock_context(state, payload=payload, contract=contract),
        "game_scale": game_scale(),
        "forecast": copy.deepcopy(qbrain.get("last_forecast")),
        "projection": copy.deepcopy(qbrain.get("last_projection")),
        "event": copy.deepcopy(state.get("event")),
        "timeline_span": timeline_span(state, contract=contract),
    }


class TemporalState:
    """Obiektowa oś czasu: zapytania o przeszłość bez mieszania jej z projekcją."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def view(self, limit=80):
        return timeline_view(self.state, limit=limit, contract=self.contract)

    def snapshots(self):
        return complete_snapshots(self.state, contract=self.contract)

    def at_generation(self, generation):
        return snapshot_at_generation(self.state, generation, contract=self.contract)

    def between(self, generation_from, generation_to):
        return entries_between_generations(self.state, generation_from, generation_to, contract=self.contract)

    def span(self):
        return timeline_span(self.state, contract=self.contract)

    def context(self, payload=None):
        return time_context(self.state, payload=payload, contract=self.contract)

    def dual_clock(self, payload=None):
        return dual_clock_context(self.state, payload=payload, contract=self.contract)

    def atto_markers(self):
        return atto_markers(self.state, contract=self.contract)

    def replay_atto(self, handler=None):
        return replay_history_atto(self.state, handler=handler, contract=self.contract)


__all__ = [
    "current_t", "timeline_entries", "complete_snapshots",
    "snapshot_at_generation", "latest_snapshot", "entries_between_generations",
    "timeline_span", "timeline_view", "time_context", "TemporalState",
    "AttoEvent", "EventQueue", "DualClock", "dual_clock_context",
    "atto_markers", "replay_history_atto",
]
