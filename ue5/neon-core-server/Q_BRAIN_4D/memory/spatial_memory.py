#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Pamięć przestrzenna Q-BRAIN 4D (v0.2 planu wersji).

Pamięć przestrzenna przechowuje dla każdego regionu i wyspy: współrzędne
Q = (x, y, z, t), historię poziomów ze snapshotów (fakty), trendy oraz —
w osobnym polu — poziomy projektowane przez Pierścień B (predykcje).
Rozdzielenie historii od projekcji jest regułą epistemiczną pamięci:
mapa pamięci pokazuje, co NEON zaobserwował, i osobno, co przewiduje.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    REGION_ALL_FIELDS,
    island_display,
    island_of_region,
    island_position,
    merge_contract as _contract,
    region_display as _region_display,
    region_position,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state
from ..time_engine.retrospection import historical_region_slopes, region_history


def _store(state, contract=None):
    ensure_qbrain_state(state, contract=contract)
    return state["qbrain"]["memory"]["spatial"]


class SpatialMemory:
    """Pamięć przestrzenna regionów i wysp archipelagu."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def update_from_world(self, forecast=None):
        """Aktualizuje pamięć przestrzenną: fakty z historii, predykcje osobno."""
        store = _store(self.state, self.contract)
        generation = int(self.state.get("generation", 0))
        slopes = historical_region_slopes(self.state, contract=self.contract)
        projected_by_region = {}
        if forecast:
            for item in forecast.get("regions", []):
                projected_by_region[item.get("region")] = item.get("projected") or {}
        updated = []
        for region in self.state.get("regions", []):
            name = region.get("region")
            position = region_position(name, self.state, generation, self.state.get("updated_at"))
            history = region_history(self.state, name, contract=self.contract)
            record = {
                "region": name,
                "region_pl": _region_display(name, self.contract),
                "island": island_of_region(name, self.state),
                "island_pl": island_display(name, self.state),
                "position": position.as_dict(),
                "current_levels": {field: int(region.get(field, 0)) for field in REGION_ALL_FIELDS},
                "current_epistemic_status": EPISTEMIC_OBSERVED_FACT,
                "history": history[-24:],
                "trends_per_generation": {
                    field: (_round(slope) if slope is not None else None)
                    for field, slope in (slopes.get(name) or {}).items()
                },
                "projected_levels": copy.deepcopy(projected_by_region.get(name)),
                "projected_epistemic_status": EPISTEMIC_PREDICTION if name in projected_by_region else None,
                "updated_generation": generation,
            }
            store[name] = record
            updated.append(name)
        return updated

    def region(self, region_name):
        record = _store(self.state, self.contract).get(region_name)
        return copy.deepcopy(record) if record else None

    def neighbors(self, region_name):
        """Sąsiedzi przestrzenni: ta sama wyspa + trasy mostów/morza/portali."""
        island = island_of_region(region_name, self.state)
        neighbors = []
        for region in self.state.get("regions", []):
            name = region.get("region")
            if name != region_name and island_of_region(name, self.state) == island:
                neighbors.append({"region": name, "relation": "same_island", "island": island})
        try:
            import archipelago as _archipelago

            port_region = {p["id"]: p["region"] for p in _archipelago.PORTS}
            for bridge in _archipelago.BRIDGES:
                if bridge["from_region"] == region_name:
                    neighbors.append({"region": bridge["to_region"], "relation": "bridge", "travel_minutes": bridge["travel_minutes"]})
                elif bridge["to_region"] == region_name:
                    neighbors.append({"region": bridge["from_region"], "relation": "bridge", "travel_minutes": bridge["travel_minutes"]})
            for route in _archipelago.SEA_ROUTES:
                source = port_region.get(route["from_port"])
                target = port_region.get(route["to_port"])
                if source == region_name and target:
                    neighbors.append({"region": target, "relation": "sea_route", "travel_minutes": route["travel_minutes"]})
                elif target == region_name and source:
                    neighbors.append({"region": source, "relation": "sea_route", "travel_minutes": route["travel_minutes"]})
        except Exception:
            pass
        for portal in self.state.get("portals", []):
            if portal.get("from_region") == region_name:
                neighbors.append({"region": portal.get("to_region"), "relation": "portal", "open": bool(portal.get("open", True))})
            elif portal.get("to_region") == region_name:
                neighbors.append({"region": portal.get("from_region"), "relation": "portal", "open": bool(portal.get("open", True))})
        seen = set()
        unique = []
        for item in neighbors:
            key = (item.get("region"), item.get("relation"))
            if key not in seen and item.get("region"):
                seen.add(key)
                unique.append(item)
        return unique

    def memory_map(self):
        """Mapa pamięci przestrzennej dla panelu NEON-a i wizualizacji."""
        store = _store(self.state, self.contract)
        if not store:
            self.update_from_world()
            store = _store(self.state, self.contract)
        islands = {}
        for record in store.values():
            islands.setdefault(record.get("island"), []).append(record.get("region"))
        return {
            "ok": True,
            "generation": int(self.state.get("generation", 0)),
            "regions": copy.deepcopy(store),
            "islands": {
                island: {
                    "name_pl": island_display(island, self.state),
                    "regions": regions,
                    "position": island_position(island, self.state, int(self.state.get("generation", 0)), self.state.get("updated_at")).as_dict(),
                }
                for island, regions in islands.items()
            },
            "epistemic_note": "Historia i poziomy bieżące są faktami; projected_levels są predykcjami Pierścienia B.",
        }

    def summary(self):
        store = _store(self.state, self.contract)
        return {
            "region_count": len(store),
            "island_count": len({r.get("island") for r in store.values()}),
            "regions_with_history": sum(1 for r in store.values() if r.get("history")),
            "regions_with_projection": sum(1 for r in store.values() if r.get("projected_levels")),
        }


def spatial_memory_view(state, contract=None):
    memory = SpatialMemory(state, contract=contract)
    return {"ok": True, "summary": memory.summary(), "map": memory.memory_map()}


__all__ = ["SpatialMemory", "spatial_memory_view"]
