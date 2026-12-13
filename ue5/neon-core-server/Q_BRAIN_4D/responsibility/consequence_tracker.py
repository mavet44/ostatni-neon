#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Śledzenie konsekwencji decyzji Q-BRAIN 4D (Algorithmic Responsibility).

Każda decyzja oparta na projekcji Q-BRAIN trafia do księgi decyzji z
przesłankami (projekcja, twierdzenia metapoznawcze, dowody) i oczekiwanymi
skutkami mierzalnymi w metrykach świata. Po horyzoncie księga mierzy
rzeczywiste skutki, klasyfikuje błędy i stosuje korekty — inteligencja
oceniana mierzalnymi wynikami, zgodnie z zasadą fundamentalną koncepcji.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import merge_contract as _contract, round_value as _round
from ..core.state_engine import projection_summary


def _responsibility():
    import responsibility as _resp

    return _resp


def expected_effects_from_projection(state, projection, chosen_index=None):
    """Oczekiwane skutki decyzji z projekcji: delty fitness i zagrożeń regionów."""
    chosen = chosen_index
    if chosen is None:
        chosen = (projection.get("recommended_variant") or {}).get("index", 1)
    variant = next((v for v in projection.get("variants", []) if v.get("index") == chosen), None)
    if variant is None:
        return []
    effects = []
    current_species = {s.get("name"): float(s.get("fitness", 1.0)) for s in state.get("species", [])}
    for species in variant.get("final_species", []):
        name = species.get("name")
        if name in current_species:
            effects.append({
                "metric": f"species_fitness:{name}",
                "expected_delta": _round(float(species.get("fitness", 1.0)) - current_species[name]),
                "tolerance": 0.35,
            })
    current_regions = {r.get("region"): r for r in state.get("regions", [])}
    region_effects = []
    for region in variant.get("final_regions", []):
        name = region.get("region")
        current = current_regions.get(name)
        if not current:
            continue
        danger_delta = int(region.get("danger", 0)) - int(current.get("danger", 0))
        if danger_delta:
            region_effects.append({
                "metric": f"region_danger:{name}",
                "expected_delta": danger_delta,
                "tolerance": 2,
            })
    effects.extend(region_effects[:6])
    return effects


class ConsequenceTracker:
    """Tracker konsekwencji decyzji Q-BRAIN w księdze odpowiedzialności."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def track_projection_decision(self, projection, chosen_index=None, generation=None,
                                  metacognition=None, source="neon_autonomous", actor="NEON"):
        """Rejestruje decyzję ewolucyjną opartą na projekcji Q-BRAIN."""
        resp = _responsibility()
        chosen = chosen_index
        if chosen is None:
            chosen = (projection.get("recommended_variant") or {}).get("index", 1)
        variant_name = self.contract["variant_names"][int(chosen)]
        premises = {
            "qbrain_projection": projection_summary(projection),
            "qbrain_scenario_probabilities": copy.deepcopy(projection.get("scenario_probabilities", [])),
            "data_refs": ["world_state", "qbrain timeline snapshots"],
        }
        if metacognition:
            premises["metacognition"] = {
                "verdict_counts": metacognition.get("verdict_counts"),
                "self_criticism_sentence": metacognition.get("self_criticism_sentence"),
                "claims_generated": metacognition.get("claims_generated"),
            }
        entry = resp.register_decision(
            self.state,
            "evolution",
            f"Ewolucja Q-BRAIN: wariant {variant_name}",
            description=projection.get("decision_reason", ""),
            source=source,
            actor=actor,
            premises=premises,
            expected_effects=expected_effects_from_projection(self.state, projection, chosen),
            horizon_generations=int(projection.get("horizon_generations", 5)),
        )
        return entry

    def track_deed_consequence(self, simulation, deed_registered=False):
        """Rejestruje konsekwencję czynu po symulacji Q-BRAIN (zadanie losu)."""
        resp = _responsibility()
        quest = simulation.get("fate_quest") or {}
        entry = resp.register_decision(
            self.state,
            "fate_quest",
            f"Zadanie losu po czynie {simulation.get('deed')}: {quest.get('title')}",
            description=simulation.get("neon_recommendation_pl", ""),
            source="neon_autonomous",
            actor="NEON",
            premises={
                "qbrain_deed_simulation": {
                    "player": simulation.get("player"),
                    "deed": simulation.get("deed"),
                    "morality_before": simulation.get("morality_before"),
                    "morality_after": simulation.get("morality_after"),
                    "fate_path_after": simulation.get("fate_path_after"),
                    "delta": copy.deepcopy(simulation.get("delta") or {}),
                    "deed_registered": bool(deed_registered),
                },
            },
            expected_effects=[{
                "metric": f"player_morality:{simulation.get('player')}",
                "expected_delta": _round(float(simulation.get("morality_after", 0)) - float(simulation.get("morality_before", 0))),
                "tolerance": 12,
            }] if simulation.get("player") else [],
            horizon_generations=1,
        )
        return entry

    def track_entropy_budget_decision(self, measurement, decision, source="neon_autonomous", actor="NEON"):
        """Rejestruje decyzję o budżecie sztucznej entropii NEON-a."""
        resp = _responsibility()
        mode = decision.get("mode", "maintain_balance")
        title = {
            "increase_artificial_entropy": "Budżet entropii: NEON zwiększa sztuczną entropię",
            "decrease_entropy_stabilize": "Budżet entropii: NEON obniża entropię i porządkuje świat",
        }.get(mode, "Budżet entropii: NEON utrzymuje równowagę entropii")
        entry = resp.register_decision(
            self.state,
            "algorithm_correction",
            title,
            description=decision.get("mode_pl", ""),
            source=source,
            actor=actor,
            premises={
                "qbrain_entropy": {
                    "measurement": copy.deepcopy(measurement),
                    "decision": copy.deepcopy(decision),
                },
                "data_refs": ["qbrain entropy measurement", "emergent signals", "qbrain prediction uncertainty"],
            },
            expected_effects=[{"metric": "generation", "expected_delta": 1, "tolerance": 1.5}],
            horizon_generations=1,
        )
        return entry

    def track_backend_delegation_decision(self, operation, comparison, result=None,
                                          source="neon_autonomous", actor="NEON"):
        """Rejestruje decyzję H o delegowaniu operacji do Q albo pozostawieniu w C."""
        resp = _responsibility()
        advantage = bool(comparison.get("advantage_demonstrated"))
        title = (
            f"Q-BRAIN H: delegowanie operacji {operation} do Q-BRAIN Q"
            if advantage else
            f"Q-BRAIN H: operacja {operation} zostaje w Q-BRAIN C"
        )
        entry = resp.register_decision(
            self.state,
            "algorithm_correction",
            title,
            description=comparison.get("reason", ""),
            source=source,
            actor=actor,
            premises={
                "qbrain_backend_delegation": {
                    "operation": operation,
                    "comparison": copy.deepcopy(comparison),
                    "result": copy.deepcopy(result or {}),
                },
                "data_refs": ["Q-BRAIN C baseline benchmark", "Q-BRAIN Q candidate status"],
            },
            expected_effects=[{"metric": "generation", "expected_delta": 1, "tolerance": 1.5}],
            horizon_generations=1,
        )
        qbrain = self.state.get("qbrain") if isinstance(self.state.get("qbrain"), dict) else None
        if qbrain is not None:
            backend = qbrain.setdefault("backend", {})
            backend["last_delegation_decision"] = {
                "decision_id": entry.get("id"),
                "operation": operation,
                "advantage_demonstrated": advantage,
                "selected_variant": comparison.get("selected_variant"),
                "reason": comparison.get("reason"),
            }
        return entry

    def evaluate_due(self, force_all=False):
        resp = _responsibility()
        return resp.evaluate_due(self.state, force_all=force_all)

    def evaluate(self, decision_id):
        resp = _responsibility()
        return resp.evaluate_decision(self.state, decision_id)

    def report(self):
        """Raport konsekwencji: decyzje Q-BRAIN, błędy, trafność projekcji."""
        resp = _responsibility()
        audit = resp.audit_view(self.state)
        decisions = resp.decisions_view(self.state, limit=50)
        qbrain_decisions = [
            d for d in decisions.get("decisions", [])
            if isinstance(d.get("premises"), dict) and (
                "qbrain_projection" in d["premises"] or "qbrain_deed_simulation" in d["premises"]
                or "qbrain_claim" in d["premises"] or "qbrain_entropy" in d["premises"]
                or "qbrain_backend_delegation" in d["premises"]
            )
        ]
        return {
            "ok": True,
            "audit": audit,
            "qbrain_decisions": qbrain_decisions,
            "qbrain_decision_count": len(qbrain_decisions),
            "projection_stats": copy.deepcopy(
                ((self.state.get("responsibility") or {}).get("projection_stats") or {})),
            "errors": resp.errors_view(self.state),
            "note": "Księga mierzy oczekiwane vs rzeczywiste skutki; błędy klasyfikowane jako przesłanka/projekcja/wykonanie/zdarzenie losowe.",
        }


def consequence_report(state, contract=None):
    return ConsequenceTracker(state, contract=contract).report()


__all__ = ["ConsequenceTracker", "expected_effects_from_projection", "consequence_report"]
