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

from ..core.coordinate_system import clamp_value as _clamp, merge_contract as _contract, round_value as _round
from ..core.state_engine import ensure_qbrain_state, projection_summary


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

    def decision_record(self, input_information=None, decision=None, reasoning="",
                        confidence=0.5, predicted_effect=None, actual_effect=None,
                        prediction_error=None, correction=None, sci_claims=None):
        """Zapis decyzji Q-BRAIN: wejście, decyzja, rozumowanie, pewność, skutek."""
        calibration = self.confidence_calibration()
        adjusted = _clamp(float(confidence) - float(calibration.get("confidence_penalty", 0.0)), 0.05, 0.95)
        return {
            "input_information": copy.deepcopy(input_information or {}),
            "decision": copy.deepcopy(decision or {}),
            "reasoning": reasoning,
            "confidence": _round(float(confidence)),
            "confidence_adjusted": _round(adjusted),
            "confidence_calibration": calibration,
            "predicted_effect": copy.deepcopy(predicted_effect or {}),
            "actual_effect": copy.deepcopy(actual_effect),
            "prediction_error": copy.deepcopy(prediction_error),
            "correction": copy.deepcopy(correction),
            "sci_claims": list(sci_claims or []),
            "principle": "Q-BRAIN nie ufa samemu sobie: decyzja ma zapis wejścia, rozumowania, pewności i skutku; po nowych danych błąd predykcji koryguje pewność.",
        }

    def track_qbrain_decision(self, title, decision_type="game_report", description="",
                              input_information=None, decision=None, reasoning="",
                              confidence=0.5, predicted_effect=None, expected_effects=None,
                              horizon_generations=1, sci_claims=None,
                              source="neon_autonomous", actor="NEON"):
        """Rejestruje dowolną decyzję Q-BRAIN z pełnym zapisem samokrytyki."""
        resp = _responsibility()
        record = self.decision_record(
            input_information=input_information, decision=decision, reasoning=reasoning,
            confidence=confidence, predicted_effect=predicted_effect, sci_claims=sci_claims)
        entry = resp.register_decision(
            self.state,
            decision_type,
            title,
            description=description,
            source=source,
            actor=actor,
            premises={
                "qbrain_decision_record": record,
                "sci_claims": list(sci_claims or []),
                "data_refs": ["qbrain epistemic journal", "world_state"],
            },
            expected_effects=expected_effects or [],
            horizon_generations=int(horizon_generations),
        )
        return entry

    def confidence_calibration(self):
        """Kalibracja pewności z historycznych błędów predykcji decyzji."""
        try:
            ensure_qbrain_state(self.state, contract=self.contract)
            store = self.state["qbrain"].setdefault("self_critical", {}).setdefault("confidence_calibration", {})
        except Exception:
            store = {}
        samples = int(store.get("samples", 0) or 0)
        mae = float(store.get("mae", 0.0) or 0.0)
        bias = float(store.get("bias", 0.0) or 0.0)
        penalty = _round(_clamp(mae * 0.15 + abs(bias) * 0.05, 0.0, 0.3))
        return {
            "samples": samples,
            "mae": _round(mae),
            "bias": _round(bias),
            "confidence_penalty": penalty,
            "last_error_class": store.get("last_error_class"),
            "last_decision_id": store.get("last_decision_id"),
            "note": "Wysoki błąd predykcji obniża pewność kolejnych cykli Q-BRAIN.",
        }

    def evaluate_prediction_error(self, decision_id):
        """Porównuje skutek przewidywany z rzeczywistym i kalibruje pewność."""
        resp = _responsibility()
        result = resp.evaluate_decision(self.state, decision_id)
        evaluation = (result or {}).get("evaluation") or result or {}
        divergences = evaluation.get("divergences") or []
        errors = []
        biases = []
        for item in divergences:
            if isinstance(item, dict):
                if item.get("abs_error") is not None:
                    errors.append(float(item["abs_error"]))
                if item.get("error") is not None:
                    biases.append(float(item["error"]))
                elif item.get("divergence") is not None:
                    biases.append(float(item["divergence"]))
        mae = float(evaluation.get("mean_abs_error", (sum(errors) / len(errors)) if errors else 0.0) or 0.0)
        bias = float(sum(biases) / len(biases)) if biases else 0.0
        try:
            ensure_qbrain_state(self.state, contract=self.contract)
            store = self.state["qbrain"].setdefault("self_critical", {}).setdefault("confidence_calibration", {})
            samples = int(store.get("samples", 0) or 0) + 1
            prev_mae = float(store.get("mae", 0.0) or 0.0)
            prev_bias = float(store.get("bias", 0.0) or 0.0)
            store["samples"] = samples
            store["mae"] = _round(((prev_mae * (samples - 1)) + mae) / samples)
            store["bias"] = _round(((prev_bias * (samples - 1)) + bias) / samples)
            store["last_error_class"] = evaluation.get("error_class") or evaluation.get("classification")
            store["last_decision_id"] = decision_id
            store["last_evaluation"] = copy.deepcopy(evaluation)
        except Exception:
            pass
        return {
            "ok": bool((result or {}).get("ok", True)),
            "decision_id": decision_id,
            "evaluation": evaluation,
            "predicted_vs_actual": copy.deepcopy(divergences),
            "mean_abs_error": _round(mae),
            "bias": _round(bias),
            "confidence_calibration": self.confidence_calibration(),
            "correction": (evaluation.get("correction") if isinstance(evaluation, dict) else None),
        }

    def track_projection_decision(self, projection, chosen_index=None, generation=None,
                                  metacognition=None, source="neon_autonomous", actor="NEON"):
        """Rejestruje decyzję ewolucyjną opartą na projekcji Q-BRAIN."""
        resp = _responsibility()
        chosen = chosen_index
        if chosen is None:
            chosen = (projection.get("recommended_variant") or {}).get("index", 1)
        variant_name = self.contract["variant_names"][int(chosen)]
        expected = expected_effects_from_projection(self.state, projection, chosen)
        premises = {
            "qbrain_projection": projection_summary(projection),
            "qbrain_scenario_probabilities": copy.deepcopy(projection.get("scenario_probabilities", [])),
            "qbrain_decision_record": self.decision_record(
                input_information={
                    "generation": int(self.state.get("generation", 0)),
                    "projection_summary": projection_summary(projection),
                    "entropy": copy.deepcopy(projection.get("entropy")),
                    "qpy_control": copy.deepcopy(projection.get("qpy_control")),
                    "atto_execution": copy.deepcopy(projection.get("atto_execution")),
                },
                decision={"chosen_variant_index": int(chosen), "chosen_variant_name": variant_name},
                reasoning=projection.get("decision_reason", ""),
                confidence=0.72,
                predicted_effect={"expected_effects": copy.deepcopy(expected)},
            ),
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
            expected_effects=expected,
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
                or "qbrain_backend_delegation" in d["premises"] or "qbrain_decision_record" in d["premises"]
            )
        ]
        return {
            "ok": True,
            "audit": audit,
            "qbrain_decisions": qbrain_decisions,
            "qbrain_decision_count": len(qbrain_decisions),
            "projection_stats": copy.deepcopy(
                ((self.state.get("responsibility") or {}).get("projection_stats") or {})),
            "confidence_calibration": self.confidence_calibration(),
            "errors": resp.errors_view(self.state),
            "note": "Księga mierzy oczekiwane vs rzeczywiste skutki; błędy klasyfikowane jako przesłanka/projekcja/wykonanie/zdarzenie losowe.",
        }


def consequence_report(state, contract=None):
    return ConsequenceTracker(state, contract=contract).report()


__all__ = ["ConsequenceTracker", "expected_effects_from_projection", "consequence_report"]
