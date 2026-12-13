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
from datetime import datetime

from ..core.coordinate_system import (
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_VERSION,
    TIMELINE_MAX_ENTRIES,
    TimeStepParameters,
    clamp_value as _clamp,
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


__all__ = [
    "current_t", "timeline_entries", "complete_snapshots",
    "snapshot_at_generation", "latest_snapshot", "entries_between_generations",
    "timeline_span", "timeline_view", "time_context", "TemporalState",
]
