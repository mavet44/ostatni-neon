#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Pamięć krótkoterminowa Q-BRAIN 4D: bieżące obserwacje świata.

Pamięć krótkoterminowa przechowuje obserwacje z bieżących pokoleń
(wydarzenie dnia, poziomy regionów, fitness gatunków, czyny, łańcuchy
emergentne) jako fakty zaobserwowane. Obserwacje starsze niż okno pamięci
zanikają; wnioski z prognoz trafiają tu wyłącznie z etykietą predykcji,
nigdy jako fakty.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state

SHORT_TERM_MAX = 240
SHORT_TERM_WINDOW_GENERATIONS = 5


def _memory(state, contract=None):
    ensure_qbrain_state(state, contract=contract)
    return state["qbrain"]["memory"]


def observe_world(state, forecast=None, contract=None, timestamp=None):
    """Buduje obserwacje bieżącego t ze stanu świata (fakty zaobserwowane)."""
    generation = int(state.get("generation", 0))
    timestamp = timestamp or _now_iso()
    observations = []
    event = state.get("event") or {}
    if event.get("title"):
        observations.append({
            "kind": "world_event",
            "generation": generation,
            "timestamp": timestamp,
            "summary": f"Wydarzenie: {event.get('title')} ({event.get('region')})",
            "data": copy.deepcopy(event),
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    for region in state.get("regions", []):
        observations.append({
            "kind": "region_levels",
            "generation": generation,
            "timestamp": timestamp,
            "summary": f"Region {region.get('region')}: poziomy świata",
            "data": {
                "region": region.get("region"),
                "levels": {
                    field: int(region.get(field, 0))
                    for field in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")
                },
            },
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    for species in state.get("species", []):
        observations.append({
            "kind": "species_fitness",
            "generation": generation,
            "timestamp": timestamp,
            "summary": f"Gatunek {species.get('name')}: fitness {species.get('fitness')}",
            "data": {"species": species.get("name"), "fitness": species.get("fitness"), "traits": list(species.get("traits", []))},
            "epistemic_status": EPISTEMIC_OBSERVED_FACT,
        })
    for deed in (state.get("deed_history") or [])[-10:]:
        if isinstance(deed, dict):
            observations.append({
                "kind": "player_deed",
                "generation": generation,
                "timestamp": deed.get("timestamp") or timestamp,
                "summary": f"Czyn {deed.get('deed')} gracza {deed.get('player')}",
                "data": copy.deepcopy(deed),
                "epistemic_status": EPISTEMIC_OBSERVED_FACT,
            })
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    for chain in emergent.get("active_chains", []):
        if isinstance(chain, dict):
            observations.append({
                "kind": "emergent_chain",
                "generation": generation,
                "timestamp": timestamp,
                "summary": f"Łańcuch emergentny {chain.get('rule_id')} ({chain.get('id')})",
                "data": {"chain_id": chain.get("id"), "rule_id": chain.get("rule_id"), "intensity": chain.get("intensity")},
                "epistemic_status": EPISTEMIC_OBSERVED_FACT,
            })
    if forecast:
        weather = (forecast.get("weather") or {})
        observations.append({
            "kind": "weather_forecast",
            "generation": generation,
            "timestamp": timestamp,
            "summary": f"Prognoza pogody: dominująca {weather.get('dominant_weather')}",
            "data": {"probabilities": copy.deepcopy(weather.get("probabilities") or {})},
            "epistemic_status": EPISTEMIC_PREDICTION,
        })
    return observations


class ShortTermMemory:
    """Pamięć krótkoterminowa z oknem pokoleń i zanikaniem obserwacji."""

    def __init__(self, state, contract=None, window_generations=SHORT_TERM_WINDOW_GENERATIONS):
        self.state = state
        self.contract = _contract(contract)
        self.window = int(window_generations)

    def _store(self):
        return _memory(self.state, self.contract)["short_term"]

    def add(self, observation):
        store = self._store()
        store.append(copy.deepcopy(observation))
        del store[:-SHORT_TERM_MAX]
        return observation

    def observe(self, forecast=None, timestamp=None):
        """Zapisuje obserwacje bieżącego t i usuwa przestarzałe."""
        observations = observe_world(self.state, forecast=forecast, contract=self.contract, timestamp=timestamp)
        for observation in observations:
            self.add(observation)
        self.decay()
        return observations

    def decay(self):
        generation = int(self.state.get("generation", 0))
        store = self._store()
        kept = [o for o in store if generation - int(o.get("generation", generation)) <= self.window]
        removed = len(store) - len(kept)
        store[:] = kept
        return removed

    def recent(self, limit=40, kind=None, facts_only=False):
        store = self._store()
        items = [o for o in store if (not kind or o.get("kind") == kind)]
        if facts_only:
            items = [o for o in items if o.get("epistemic_status") == EPISTEMIC_OBSERVED_FACT]
        return copy.deepcopy(items[-int(limit):])

    def summary(self):
        store = self._store()
        by_kind = {}
        by_status = {}
        for observation in store:
            by_kind[observation.get("kind")] = by_kind.get(observation.get("kind"), 0) + 1
            by_status[observation.get("epistemic_status")] = by_status.get(observation.get("epistemic_status"), 0) + 1
        return {
            "count": len(store),
            "window_generations": self.window,
            "by_kind": by_kind,
            "by_epistemic_status": by_status,
            "latest": copy.deepcopy(store[-1]) if store else None,
        }


def short_term_view(state, limit=40, contract=None):
    memory = ShortTermMemory(state, contract=contract)
    return {"ok": True, "summary": memory.summary(), "observations": memory.recent(limit=limit)}


__all__ = ["ShortTermMemory", "observe_world", "short_term_view", "SHORT_TERM_MAX"]
