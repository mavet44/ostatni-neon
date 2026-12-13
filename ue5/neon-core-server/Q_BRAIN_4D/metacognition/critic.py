#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Krytyk metapoznawczy Q-BRAIN 4D: NEON atakuje własne twierdzenia.

Krytyk szuka kontrprzykładów, alternatywnych wyjaśnień i błędów epistemicznych
— zwłaszcza traktowania predykcji lub scenariusza kontrfaktycznego jako faktu.
Twierdzenia zarejestrowane w SCI przechodzą dodatkowo krytykę SCI; krytyki
lokalne dotyczą twierdzeń Q-BRAIN spoza rodzajów SCI.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    merge_contract as _contract,
    region_display as _region_display,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state


def _critique(kind, text, severity, strength, alternative=None):
    return {
        "kind": kind,
        "text": text,
        "severity": severity,
        "strength": strength,
        "alternative": alternative,
    }


class ClaimCritic:
    """Krytyk twierdzeń Q-BRAIN z integracją krytyki SCI."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _region_state(self, region):
        for item in self.state.get("regions", []):
            if item.get("region") == region:
                return item
        return {}

    def critique(self, claim):
        """Lokalne krytyki twierdzenia Q-BRAIN (przed weryfikacją dowodów)."""
        critiques = []
        text = str(claim.get("text") or "")
        kind = claim.get("kind")
        payload = claim.get("payload") or {}
        parameters = payload.get("parameters") or {}
        evidence = claim.get("evidence") or []
        confidence = float(claim.get("confidence", 0.5))

        critiques.append(_critique(
            "missing_evidence",
            "Twierdzenie nie może stać się decyzją tylko dlatego, że model je wygenerował; wymaga jawnych dowodów z danych świata.",
            "medium", 0.35,
            "Model może pomylić korelację sygnałów z przyczyną albo pojedynczy stan świata z trwałą regułą.",
        ))
        if not evidence:
            critiques.append(_critique(
                "no_evidence_listed",
                "Twierdzenie nie wymienia dowodów; bez nich pozostaje hipotezą roboczą.",
                "high", 0.6,
                "Dowody mogą istnieć w stanie świata, ale muszą zostać wskazane jawnie.",
            ))
        premises = claim.get("premises") or []
        if not premises:
            critiques.append(_critique(
                "missing_premises",
                "Brak jawnych przesłanek: Q-BRAIN nie ufa samemu sobie, więc hipoteza bez przesłanek nie może przejść do działania.",
                "high", 0.65,
                "Przesłanki mogą wynikać z wejścia informacyjnego, ale muszą zostać zapisane w twierdzeniu.",
            ))
        if kind == "region_safety" and not (payload.get("region") or parameters.get("region")):
            critiques.append(_critique(
                "missing_region_premise",
                "Twierdzenie o bezpieczeństwie regionu nie wskazuje regionu; bez regionu nie ma dowodu sejsmicznego.",
                "critical", 0.85,
                "Bezpieczeństwo może dotyczyć regionu zawsze bezpiecznego, ale region musi być jawny.",
            ))
        if kind == "evolution_variant" and not any("wynik decyzyjny" in str(e) for e in evidence):
            critiques.append(_critique(
                "missing_projection_premise",
                "Wybór wariantu ewolucji bez wyniku decyzyjnego projekcji jest deklaracją, nie wnioskiem Pierścienia B.",
                "high", 0.7,
                "Projekcja mogła zostać obliczona, ale jej wynik musi być przesłanką twierdzenia.",
            ))
        if kind in ("qbrain_causal_hypothesis", "region_safety", "evolution_variant"):
            critiques.append(_critique(
                "ring_a_cause_required",
                "Pierścień A musi wskazać przyczynę ewentualnego błędu w historii: trend, decyzję, zdarzenie albo brakującą przesłankę.",
                "medium", 0.45,
                "Błąd może być losowy, ale losowość też musi zostać odróżniona od błędu przesłanki.",
            ))
        if confidence > 0.85 and claim.get("epistemic_status") in (EPISTEMIC_PREDICTION, EPISTEMIC_COUNTERFACTUAL):
            critiques.append(_critique(
                "overconfident_prediction",
                "Predykcja lub scenariusz kontrfaktyczny nie może mieć pewności faktu; niepewność rośnie z horyzontem t.",
                "high", 0.7,
                "Wysoka pewność mogłaby wynikać z reguły świata (np. region zawsze bezpieczny), nie z projekcji.",
            ))
        if claim.get("epistemic_status") == EPISTEMIC_OBSERVED_FACT and kind in ("evolution_variant", "qbrain_trajectory_risk"):
            critiques.append(_critique(
                "prediction_as_fact",
                "Wynik projekcji został oznaczony jako fakt zaobserwowany; to błąd epistemiczny — projekcja jest scenariuszem.",
                "critical", 0.9,
                "Faktem jest wyłącznie to, że projekcja została obliczona, nie jej przyszły wynik.",
            ))

        region = payload.get("region") or parameters.get("region")
        if kind == "region_safety" and region:
            region_state = self._region_state(region)
            seismic = int(region_state.get("seismic_activity", 0))
            danger = int(region_state.get("danger", 0))
            asserted_safe = bool(parameters.get("asserted_safe", True))
            display = _region_display(region, self.contract)
            if asserted_safe and seismic > 0:
                critiques.append(_critique(
                    "counterexample_seismic",
                    f"Kontrprzykład: {display} ma aktywność sejsmiczną {seismic}/10, więc nie może być w pełni bezpieczny dla domów.",
                    "critical", 0.9,
                    "Region może być względnie spokojny między wstrząsami, ale bezpieczeństwo warunkowe to nie pełne bezpieczeństwo.",
                ))
            if asserted_safe and danger >= 5:
                critiques.append(_critique(
                    "danger_not_only_seismic",
                    f"Bezpieczeństwo domów to nie tylko sejsmika: zagrożenie regionu {display} wynosi {danger}/10.",
                    "high", 0.55,
                    "Dom może przetrwać wstrząsy, ale nadal być zagrożony stworzeniami lub ruinami.",
                ))
        if kind == "evolution_variant":
            critiques.append(_critique(
                "projection_horizon",
                "Wybór wariantu oparty na projekcji 5 pokoleń może nie widzieć kosztów dalszego horyzontu ani decyzji graczy.",
                "medium", 0.45,
                "Wariant odrzucony w horyzoncie 5 pokoleń mógłby być lepszy w dłuższym czasie — dlatego trafia do pamięci kontrfaktycznej.",
            ))
        if kind == "qbrain_causal_hypothesis":
            critiques.append(_critique(
                "causality_gap",
                "Współwystępowanie trendów nie dowodzi przyczyny; hipoteza przyczynowa wymaga weryfikacji SCI i księgi decyzji.",
                "high", 0.6,
                "Przyczyną mogło być wydarzenie losowe, decyzja admina albo czyn gracza spoza okna retrospekcji.",
            ))
        if kind == "qbrain_neural_risk":
            critiques.append(_critique(
                "neural_opacity",
                "Aktywacja sieci neuronów jest sygnałem modelu, nie pomiarem świata; wymaga porównania z metrykami stanu.",
                "medium", 0.5,
                "Sieć mogła nauczyć się wag na błędnych przesłankach; benchmarki mierzą jej trafność.",
            ))
        if "zawsze" in text.lower() and kind not in ("region_safety",):
            critiques.append(_critique(
                "absolute_scope",
                "Twierdzenie używa zakresu absolutnego („zawsze”); zakres musi być ograniczony do regionu, gatunku albo pokolenia.",
                "medium", 0.4,
                "Twierdzenie może być prawdziwe lokalnie, ale fałszywe w innym regionie lub czasie.",
            ))
        return critiques

    def critique_with_sci(self, claim):
        """Krytyka lokalna + krytyka SCI dla twierdzeń zarejestrowanych w SCI."""
        local = self.critique(claim)
        sci_result = None
        claim_id = claim.get("sci_claim_id")
        if claim_id:
            ensure_qbrain_state(self.state, contract=self.contract)
            try:
                import sci as _sci

                sci_result = _sci.critique_claim(self.state, claim_id=claim_id, contract=self.contract)
            except Exception as exc:  # pragma: no cover
                sci_result = {"ok": False, "error": str(exc)}
        return {
            "claim_text": claim.get("text"),
            "kind": claim.get("kind"),
            "sci_claim_id": claim_id,
            "local_critiques": local,
            "sci_critique": sci_result,
            "max_severity": self._max_severity(local, sci_result),
        }

    @staticmethod
    def _max_severity(local, sci_result):
        order = {"low": 1, "medium": 2, "high": 3, "critical": 4}
        severities = [c.get("severity", "low") for c in local]
        if isinstance(sci_result, dict):
            for critique in (sci_result.get("claim") or {}).get("critiques", []) if isinstance(sci_result.get("claim"), dict) else []:
                severities.append(critique.get("severity", "low"))
        if not severities:
            return "low"
        return max(severities, key=lambda s: order.get(s, 0))

    def critique_all(self, claims):
        return [self.critique_with_sci(claim) for claim in claims]


class CycleCritic:
    """Meta-ocena całego cyklu samokrytyki, nie tylko pojedynczego wyniku."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def meta_assess(self, claims, critiques, verifications, revisions, rings=None,
                    prediction_error=None):
        claims = claims or []
        critiques = critiques or []
        verifications = verifications or []
        revisions = revisions or []
        total = max(1, len(claims))
        sci_registered = sum(1 for c in claims if c.get("sci_claim_id"))
        evidence_coverage = sum(1 for c in claims if c.get("evidence")) / total
        premises_coverage = sum(1 for c in claims if c.get("premises")) / total
        verdict_counts = {}
        for verification in verifications:
            verdict_counts[verification.get("verdict")] = verdict_counts.get(verification.get("verdict"), 0) + 1
        refuted = verdict_counts.get("refuted", 0)
        inconclusive = verdict_counts.get("inconclusive", 0)
        journaled = sum(1 for r in revisions if (r.get("journal_entry") or {}).get("id"))
        ring_a_markers = len(((rings or {}).get("ring_a") or {}).get("markers") or [])
        ring_b_markers = len(((rings or {}).get("ring_b") or {}).get("markers") or [])
        ring_coverage = 1.0 if ring_a_markers and ring_b_markers else (0.5 if ring_a_markers or ring_b_markers else 0.0)
        mae = (prediction_error or {}).get("mean_abs_error") if isinstance(prediction_error, dict) else None
        prediction_penalty = 0.0
        if mae is not None:
            prediction_penalty = min(0.25, float(mae) * 0.1)
        quality = (
            0.22 * evidence_coverage
            + 0.18 * premises_coverage
            + 0.2 * (sci_registered / total)
            + 0.18 * (journaled / total)
            + 0.12 * ring_coverage
            + 0.1 * (1.0 - (inconclusive / total))
            - prediction_penalty
        )
        quality = _round(max(0.0, min(1.0, quality)))
        grade = "wysoka" if quality >= 0.75 else "średnia" if quality >= 0.5 else "niska"
        weaknesses = []
        if evidence_coverage < 0.8:
            weaknesses.append("część twierdzeń ma słabe pokrycie dowodami")
        if sci_registered < total:
            weaknesses.append("nie wszystkie twierdzenia są rodzajami SCI; lokalne twierdzenia wymagają lokalnych dowodów")
        if inconclusive:
            weaknesses.append(f"{inconclusive} twierdzeń pozostało nierozstrzygniętych")
        if refuted:
            weaknesses.append(f"{refuted} twierdzeń odrzucono; przyczyny błędów muszą trafić do Pierścienia A i księgi")
        if mae is not None and float(mae) > 0.5:
            weaknesses.append(f"błąd predykcji decyzji jest wysoki (MAE {mae}); pewność kolejnych cykli obniżona")
        strengths = []
        if journaled == len(claims) and claims:
            strengths.append("każde twierdzenie ma wpis w dzienniku epistemicznym")
        if ring_coverage == 1.0:
            strengths.append("oba pierścienie dostarczyły kontekstu: przyczyny (A) i konsekwencje (B)")
        if sci_registered:
            strengths.append(f"{sci_registered} twierdzeń przeszło wspólny silnik SCI METASeed")
        return {
            "quality_score": quality,
            "grade": grade,
            "claims_total": len(claims),
            "sci_registered": sci_registered,
            "evidence_coverage": _round(evidence_coverage),
            "premises_coverage": _round(premises_coverage),
            "journaled": journaled,
            "verdict_counts": verdict_counts,
            "ring_coverage": ring_coverage,
            "ring_a_markers": ring_a_markers,
            "ring_b_markers": ring_b_markers,
            "prediction_error": copy.deepcopy(prediction_error),
            "strengths": strengths,
            "weaknesses": weaknesses,
            "principle": "Q-BRAIN nie ufa samemu sobie: moduł krytyczny ocenia jakość całego procesu, nie tylko wynik.",
        }


def critique_claims(state, claims, contract=None):
    return ClaimCritic(state, contract=contract).critique_all(claims)


__all__ = ["ClaimCritic", "CycleCritic", "critique_claims"]
