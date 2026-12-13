#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Pamięć epizodyczna i kontrfaktyczna Q-BRAIN 4D.

Pamięć epizodyczna przechowuje epizody świata: czyny graczy, wydarzenia,
decyzje ewolucji i łańcuchy emergentne — jako fakty zaobserwowane.
Pamięć kontrfaktyczna przechowuje scenariusze symulowane, lecz
niezaobserwowane: niewybrane warianty ewolucji, symulacje czynów, które
nie nastąpiły, oraz odrzucone trajektorie. Kontrfaktyki są zawsze oznaczone
``counterfactual`` i porównywane później z rzeczywistym stanem, co daje
mierzalną trafność predykcji (zasada fundamentalna koncepcji).
"""

from __future__ import annotations

import copy
import hashlib
import json
from dataclasses import dataclass, field

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_SIMULATION,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state

EPISODIC_MAX = 400
COUNTERFACTUAL_MAX = 300


def _episode_id(kind, generation, summary):
    raw = f"{kind}|{generation}|{summary}".encode("utf-8")
    return "EP-" + hashlib.sha256(raw).hexdigest()[:10].upper()


@dataclass
class Episode:
    """Epizod pamięci: zdarzenie zaobserwowane albo scenariusz kontrfaktyczny."""

    episode_id: str
    kind: str
    generation: int
    summary: str
    epistemic_status: str = EPISTEMIC_OBSERVED_FACT
    region: str | None = None
    actors: list = field(default_factory=list)
    outcome: dict = field(default_factory=dict)
    uncertainty: float | None = None
    timestamp: str | None = None

    def as_dict(self):
        return {
            "id": self.episode_id,
            "kind": self.kind,
            "generation": int(self.generation),
            "summary": self.summary,
            "epistemic_status": self.epistemic_status,
            "region": self.region,
            "actors": list(self.actors),
            "outcome": copy.deepcopy(self.outcome),
            "uncertainty": self.uncertainty,
            "timestamp": self.timestamp,
        }


def _memory(state, contract=None):
    ensure_qbrain_state(state, contract=contract)
    return state["qbrain"]["memory"]


class EpisodicMemory:
    """Pamięć epizodyczna: fakty świata w formie epizodów."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _store(self):
        return _memory(self.state, self.contract)["episodic"]

    def add(self, episode):
        store = self._store()
        data = episode.as_dict() if isinstance(episode, Episode) else copy.deepcopy(episode)
        if any(existing.get("id") == data.get("id") for existing in store):
            return data
        store.append(data)
        del store[:-EPISODIC_MAX]
        return data

    def record_world_episodes(self):
        """Zapisuje epizody ze stanu: wydarzenie, czyny, decyzje, emergencja."""
        generation = int(self.state.get("generation", 0))
        added = []
        event = self.state.get("event") or {}
        if event.get("title"):
            added.append(self.add(Episode(
                episode_id=_episode_id("world_event", generation, f"{event.get('title')}:{event.get('region')}"),
                kind="world_event",
                generation=generation,
                summary=f"Wydarzenie świata: {event.get('title')} ({event.get('region')})",
                region=event.get("region"),
                outcome={"seismic": bool(event.get("seismic")), "magnitude": event.get("magnitude")},
                timestamp=event.get("occurred_at"),
            )))
        for deed in self.state.get("deed_history") or []:
            if not isinstance(deed, dict):
                continue
            added.append(self.add(Episode(
                episode_id=_episode_id("player_deed", generation, f"{deed.get('player')}:{deed.get('deed')}:{deed.get('timestamp')}"),
                kind="player_deed",
                generation=generation,
                summary=f"Czyn {deed.get('deed')} gracza {deed.get('player')}",
                region=deed.get("region"),
                actors=[deed.get("player")] if deed.get("player") else [],
                outcome={
                    "morality_after": deed.get("morality_after"),
                    "fate_path": deed.get("fate_path"),
                },
                timestamp=deed.get("timestamp"),
            )))
        qbrain = self.state.get("qbrain") or {}
        for decision in qbrain.get("decision_log", []):
            added.append(self.add(Episode(
                episode_id=_episode_id("evolution_decision", decision.get("generation", generation), str(decision.get("decision_reason"))[:80]),
                kind="evolution_decision",
                generation=int(decision.get("generation", generation)),
                summary=f"Decyzja ewolucji pokolenia {decision.get('generation')}: {(decision.get('recommended_variant') or {}).get('name')}",
                outcome={"chosen_index": decision.get("chosen_index"), "decision_reason": decision.get("decision_reason")},
                timestamp=decision.get("timestamp"),
            )))
        emergent = self.state.get("emergent") if isinstance(self.state.get("emergent"), dict) else {}
        for chain in emergent.get("active_chains", []):
            if isinstance(chain, dict):
                scope = chain.get("scope") or {}
                added.append(self.add(Episode(
                    episode_id=_episode_id("emergent_chain", generation, str(chain.get("id"))),
                    kind="emergent_chain",
                    generation=generation,
                    summary=f"Łańcuch emergentny {chain.get('rule_id')} ({chain.get('id')})",
                    region=scope.get("region") if isinstance(scope, dict) else None,
                    outcome={"intensity": chain.get("intensity"), "rule_id": chain.get("rule_id")},
                )))
        return added

    def episodes(self, kind=None, limit=80):
        store = self._store()
        items = [e for e in store if not kind or e.get("kind") == kind]
        return copy.deepcopy(items[-int(limit):])

    def summary(self):
        store = self._store()
        by_kind = {}
        for episode in store:
            by_kind[episode.get("kind")] = by_kind.get(episode.get("kind"), 0) + 1
        return {"count": len(store), "by_kind": by_kind}


class CounterfactualMemory:
    """Pamięć kontrfaktyczna: scenariusze symulowane, lecz niezaobserwowane."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _store(self):
        return _memory(self.state, self.contract)["counterfactual"]

    def add(self, episode):
        store = self._store()
        data = episode.as_dict() if isinstance(episode, Episode) else copy.deepcopy(episode)
        data["epistemic_status"] = EPISTEMIC_COUNTERFACTUAL
        if any(existing.get("id") == data.get("id") for existing in store):
            return data
        store.append(data)
        del store[:-COUNTERFACTUAL_MAX]
        return data

    def record_projection_counterfactuals(self, projection, chosen_index=None):
        """Niewybrane i odrzucone warianty projekcji jako kontrfaktyki."""
        added = []
        generation = int((projection.get("current_t") or {}).get("generation", self.state.get("generation", 0)))
        recommended = (projection.get("recommended_variant") or {}).get("index")
        chosen = recommended if chosen_index is None else chosen_index
        for variant in projection.get("variants", []):
            if variant.get("index") == chosen and not variant.get("rejected"):
                continue
            final_metrics = (variant.get("points") or [{}])[-1].get("metrics", {})
            added.append(self.add(Episode(
                episode_id=_episode_id("counterfactual_variant", generation, f"{variant.get('index')}:{projection.get('base_seed')}"),
                kind="counterfactual_variant",
                generation=generation,
                summary=(
                    f"Scenariusz niezaobserwowany: wariant {variant.get('name')} "
                    f"({'odrzucony' if variant.get('rejected') else 'niewybrany'}) na horyzoncie "
                    f"{projection.get('horizon_generations')} pokoleń"
                ),
                epistemic_status=EPISTEMIC_COUNTERFACTUAL,
                outcome={
                    "variant_index": variant.get("index"),
                    "variant_name": variant.get("name"),
                    "decision_score": variant.get("decision_score"),
                    "max_risk": variant.get("max_risk"),
                    "min_fitness": variant.get("min_fitness"),
                    "rejected": variant.get("rejected"),
                    "final_metrics": copy.deepcopy(final_metrics),
                    "horizon_generations": projection.get("horizon_generations"),
                    "evaluate_at_generation": generation + int(projection.get("horizon_generations", 5)),
                },
                uncertainty=variant.get("avg_uncertainty"),
                timestamp=_now_iso(),
            )))
        return added

    def record_deed_counterfactual(self, simulation):
        """Symulacja czynu, który nie został zarejestrowany, jako kontrfaktyk."""
        generation = int(self.state.get("generation", 0))
        return self.add(Episode(
            episode_id=_episode_id("counterfactual_deed", generation, f"{simulation.get('player')}:{simulation.get('deed')}:{simulation.get('region')}"),
            kind="counterfactual_deed",
            generation=generation,
            summary=f"Scenariusz niezaobserwowany: czyn {simulation.get('deed')} gracza {simulation.get('player')} (tylko symulacja)",
            epistemic_status=EPISTEMIC_COUNTERFACTUAL,
            region=simulation.get("region"),
            actors=[simulation.get("player")] if simulation.get("player") else [],
            outcome={
                "morality_after": simulation.get("morality_after"),
                "fate_path_after": simulation.get("fate_path_after"),
                "delta": copy.deepcopy(simulation.get("delta") or {}),
                "neon_recommendation": simulation.get("neon_recommendation"),
            },
            timestamp=_now_iso(),
        ))

    def counterfactuals(self, kind=None, limit=80):
        store = self._store()
        items = [e for e in store if not kind or e.get("kind") == kind]
        return copy.deepcopy(items[-int(limit):])

    def evaluate_counterfactuals(self, actual_state=None):
        """Porównuje kontrfaktyki po horyzoncie z rzeczywistym stanem (MAE)."""
        actual_state = actual_state or self.state
        generation = int(actual_state.get("generation", 0))
        actual_metrics = calculate_metrics(actual_state.get("species", []), actual_state.get("regions", []))
        evaluations = []
        for episode in self._store():
            outcome = episode.get("outcome") or {}
            evaluate_at = outcome.get("evaluate_at_generation")
            if evaluate_at is None or generation < int(evaluate_at):
                continue
            final_metrics = outcome.get("final_metrics") or {}
            errors = {}
            for key in ("mean_fitness", "min_fitness", "avg_danger", "risk"):
                if key in final_metrics and key in actual_metrics:
                    errors[key] = _round(abs(float(final_metrics[key]) - float(actual_metrics[key])))
            if errors:
                evaluations.append({
                    "episode_id": episode.get("id"),
                    "variant_name": outcome.get("variant_name"),
                    "evaluate_at_generation": evaluate_at,
                    "actual_generation": generation,
                    "abs_errors": errors,
                    "mean_abs_error": _round(sum(errors.values()) / len(errors)),
                    "note": "Kontrfaktyk porównany z rzeczywistym stanem; błąd mierzy trafność scenariusza, nie fakt.",
                    "epistemic_status": EPISTEMIC_COUNTERFACTUAL,
                })
        mae = None
        if evaluations:
            mae = _round(sum(e["mean_abs_error"] for e in evaluations) / len(evaluations))
        return {
            "ok": True,
            "evaluated": len(evaluations),
            "mean_abs_error": mae,
            "evaluations": evaluations,
        }

    def summary(self):
        store = self._store()
        by_kind = {}
        for episode in store:
            by_kind[episode.get("kind")] = by_kind.get(episode.get("kind"), 0) + 1
        return {"count": len(store), "by_kind": by_kind, "epistemic_status": EPISTEMIC_COUNTERFACTUAL}


def episodic_memory_view(state, contract=None):
    episodic = EpisodicMemory(state, contract=contract)
    counterfactual = CounterfactualMemory(state, contract=contract)
    return {
        "ok": True,
        "episodic": {"summary": episodic.summary(), "episodes": episodic.episodes()},
        "counterfactual": {
            "summary": counterfactual.summary(),
            "episodes": counterfactual.counterfactuals(),
            "evaluation": counterfactual.evaluate_counterfactuals(),
        },
        "epistemic_note": "Epizody są faktami zaobserwowanymi; kontrfaktyki są scenariuszami symulowanymi i niezaobserwowanymi.",
    }


__all__ = [
    "Episode", "EpisodicMemory", "CounterfactualMemory", "episodic_memory_view",
]
