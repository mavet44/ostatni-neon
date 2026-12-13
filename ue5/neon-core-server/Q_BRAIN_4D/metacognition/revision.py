#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Silnik rewizji Q-BRAIN 4D i dziennik epistemiczny NEON-a.

Rewizja zamyka cykl metapoznawczy: po krytyce i weryfikacji twierdzenie
zmienia pewność i status epistemiczny, a każda zmiana trafia do dziennika
epistemicznego (twierdzenia, dowody, niepewność, zmiany). Dziennik jest
zintegrowany z SCI (poprawki twierdzeń) i księgą Algorithmic Responsibility
(istotne rewizje rejestrowane jako decyzje z przesłankami). Rewizja nigdy
nie zamienia predykcji w fakt bez dowodów obserwacyjnych.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_JOURNAL_MAX_ENTRIES,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    clamp_value as _clamp,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state
from .critic import ClaimCritic, CycleCritic
from .generator import ClaimGenerator
from .verifier import VERDICT_INCONCLUSIVE, VERDICT_PARTIALLY, VERDICT_REFUTED, VERDICT_SUPPORTED, ClaimVerifier

SELF_CRITICAL_PRINCIPLE = "Q-BRAIN nie ufa samemu sobie: żaden wynik nie trafia do działania bez cyklu Generator → Krytyk → Weryfikator dowodów → Rewizja → Dziennik epistemiczny."
ACTION_ALLOW = "allow_action"
ACTION_CAUTION = "allow_with_caution"
ACTION_BLOCK = "block_action"


class EpistemicJournal:
    """Dziennik epistemiczny: twierdzenia, dowody, niepewność i zmiany."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _store(self):
        ensure_qbrain_state(self.state, contract=self.contract)
        return self.state["qbrain"]["epistemic_journal"]

    def record(self, claim, critique=None, verification=None, revision=None):
        store = self._store()
        revision = revision or {}
        verification = verification or {}
        uncertainty = _round(1.0 - float(verification.get("confidence", claim.get("confidence", 0.5))))
        entry = {
            "id": f"EPI-{len(store) + 1:05d}",
            "timestamp": _now_iso(),
            "generation": int(self.state.get("generation", 0)),
            "claim_text": claim.get("text"),
            "original_claim": claim.get("text"),
            "claim_kind": claim.get("kind"),
            "sci_claim_id": claim.get("sci_claim_id"),
            "input_information": copy.deepcopy(claim.get("input_refs", [])),
            "premises": copy.deepcopy(claim.get("premises", [])),
            "reasoning": claim.get("reasoning"),
            "epistemic_status_before": claim.get("epistemic_status"),
            "confidence_before": claim.get("confidence"),
            "critiques": copy.deepcopy((critique or {}).get("local_critiques", [])),
            "max_critique_severity": (critique or {}).get("max_severity"),
            "verdict": verification.get("verdict"),
            "assessment": {
                "verdict": verification.get("verdict"),
                "confidence": verification.get("confidence"),
                "summary": verification.get("summary"),
                "max_critique_severity": (critique or {}).get("max_severity"),
            },
            "evidence": copy.deepcopy(verification.get("evidence", [])),
            "uncertainty": uncertainty,
            "uncertainty_level": uncertainty,
            "corrections": {
                "corrected_text": verification.get("corrected_text"),
                "revised_text": revision.get("revised_text"),
                "change": revision.get("change"),
                "confidence_after": revision.get("confidence_after"),
                "epistemic_status_after": revision.get("epistemic_status_after"),
            },
            "error_analysis": copy.deepcopy(verification.get("error_analysis") or {}),
            "error_cause": (verification.get("error_analysis") or {}).get("error_category"),
            "ring_a_analysis": copy.deepcopy(verification.get("ring_a_analysis") or {}),
            "ring_b_consequences": copy.deepcopy(verification.get("ring_b_consequences") or {}),
            "usable_for_action": bool(revision.get("usable_for_decision")),
            "action_gate": revision.get("action_gate"),
            "revision": copy.deepcopy(revision),
            "self_criticism_sentence": verification.get("self_criticism_sentence"),
        }
        store.append(entry)
        del store[:-EPISTEMIC_JOURNAL_MAX_ENTRIES]
        return copy.deepcopy(entry)

    def entries(self, limit=80, kind=None):
        store = self._store()
        items = [e for e in store if not kind or e.get("claim_kind") == kind]
        return copy.deepcopy(items[-int(limit):])

    def summary(self):
        store = self._store()
        by_verdict = {}
        for entry in store:
            by_verdict[entry.get("verdict")] = by_verdict.get(entry.get("verdict"), 0) + 1
        return {
            "count": len(store),
            "by_verdict": by_verdict,
            "latest": copy.deepcopy(store[-1]) if store else None,
        }

    def shared_view(self, limit=40):
        """Wspólny dziennik Q-BRAIN + SCI/METASeed (bez duplikowania logiki SCI)."""
        sci_summary = None
        sci_errors = None
        metaseed_engine = None
        try:
            import sci as _sci

            sci_summary = _sci.sci_summary(self.state)
            sci_errors = _sci.errors_view(self.state)
        except Exception:
            sci_summary = None
        try:
            import metaseed as _metaseed

            view = _metaseed.state_view(self.state)
            metaseed_engine = view.get("sci_engine") or (view.get("metaseed") or {}).get("sci_engine")
        except Exception:
            metaseed_engine = None
        entries = self.entries(limit=limit)
        return {
            "ok": True,
            "shared": True,
            "principle": SELF_CRITICAL_PRINCIPLE,
            "qbrain_journal": {"summary": self.summary(), "entries": entries},
            "sci_summary": sci_summary,
            "sci_errors": sci_errors,
            "metaseed_sci_engine": metaseed_engine or "sci",
            "note": "Q-BRAIN wywołuje SCI METASeed przez sci.py; dziennik Q-BRAIN przechowuje ocenę, dowody, poprawki i niepewność każdego twierdzenia.",
        }


class RevisionEngine:
    """Silnik rewizji: aktualizuje twierdzenia po weryfikacji i zapisuje zmiany."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)
        self.journal = EpistemicJournal(state, contract=contract)

    def revise(self, claim, critique=None, verification=None, register_responsibility=False):
        verdict = (verification or {}).get("verdict", VERDICT_INCONCLUSIVE)
        confidence_after = float((verification or {}).get("confidence", claim.get("confidence", 0.5)))
        status_before = claim.get("epistemic_status", EPISTEMIC_HYPOTHESIS)
        status_after = (verification or {}).get("epistemic_status_after", status_before)
        revised_text = claim.get("text")
        change = "bez zmiany statusu"
        if verdict == VERDICT_REFUTED:
            status_after = EPISTEMIC_HYPOTHESIS
            revised_text = (verification or {}).get("corrected_text") or f"[odrzucone] {claim.get('text')}"
            change = "twierdzenie odrzucone po weryfikacji; rewizja poprawia treść, pewność obniżona, status cofnięty do hipotezy"
        elif verdict == VERDICT_SUPPORTED:
            if status_before == EPISTEMIC_PREDICTION:
                status_after = EPISTEMIC_PREDICTION
                change = "predykcja wsparta dowodami modelu; pozostaje predykcją, nie faktem"
            elif status_after == EPISTEMIC_OBSERVED_FACT:
                change = "twierdzenie potwierdzone dowodami obserwacyjnymi; status: fakt zaobserwowany"
            else:
                change = "twierdzenie wsparte dowodami; pewność zaktualizowana"
        elif verdict == VERDICT_PARTIALLY:
            change = "twierdzenie częściowo wsparte; zakres zawężony do dowodów"
        else:
            change = "brak rozstrzygnięcia; twierdzenie pozostaje hipotezą z jawnie oznaczoną niepewnością"
        if verdict == VERDICT_PARTIALLY and (verification or {}).get("corrected_text"):
            revised_text = (verification or {}).get("corrected_text")
        action_gate = ACTION_ALLOW if verdict == VERDICT_SUPPORTED else (
            ACTION_CAUTION if verdict == VERDICT_PARTIALLY else ACTION_BLOCK)
        revision = {
            "verdict": verdict,
            "confidence_before": claim.get("confidence"),
            "confidence_after": _round(_clamp(confidence_after, 0.05, 0.95)),
            "epistemic_status_before": status_before,
            "epistemic_status_after": status_after,
            "revised_text": revised_text,
            "corrected_text": (verification or {}).get("corrected_text"),
            "error_analysis": copy.deepcopy((verification or {}).get("error_analysis") or {}),
            "ring_a_analysis": copy.deepcopy((verification or {}).get("ring_a_analysis") or {}),
            "ring_b_consequences": copy.deepcopy((verification or {}).get("ring_b_consequences") or {}),
            "change": change,
            "usable_for_decision": verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY),
            "usable_for_action": verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY),
            "action_gate": action_gate,
            "decision_use_note": (
                "Decyzje NEON-a mogą opierać się na twierdzeniach zweryfikowanych "
                "albo jawnie oznaczonych jako hipotezy (polityka SCI)."
            ),
        }
        journal_entry = self.journal.record(claim, critique=critique, verification=verification, revision=revision)
        responsibility_decision = None
        if register_responsibility and verdict == VERDICT_REFUTED:
            responsibility_decision = self._register_revision_decision(claim, verification, revision)
        return {
            "claim": copy.deepcopy(claim),
            "revision": revision,
            "journal_entry": journal_entry,
            "responsibility_decision": responsibility_decision,
        }

    def _register_revision_decision(self, claim, verification, revision):
        try:
            import responsibility as _responsibility
        except Exception:
            return None
        entry = _responsibility.register_decision(
            self.state,
            "algorithm_correction",
            f"Rewizja twierdzenia Q-BRAIN: {str(claim.get('text'))[:80]}",
            description=revision.get("change", ""),
            source="neon_autonomous",
            actor="NEON",
            premises={
                "qbrain_claim": claim.get("text"),
                "claim_kind": claim.get("kind"),
                "sci_claim_id": claim.get("sci_claim_id"),
                "verdict": (verification or {}).get("verdict"),
                "evidence": copy.deepcopy((verification or {}).get("evidence", [])),
            },
            expected_effects=[],
            horizon_generations=1,
        )
        return entry

    def revise_all(self, claims, critiques, verifications, register_responsibility=False):
        results = []
        for claim, critique, verification in zip(claims, critiques, verifications):
            results.append(self.revise(
                claim, critique=critique, verification=verification,
                register_responsibility=register_responsibility))
        return results


class SelfCriticalEngine:
    """Wspólny silnik samokrytyki Q-BRAIN + SCI METASeed.

    Generator tworzy hipotezy, Krytyk szuka sprzeczności i brakujących
    przesłanek, Weryfikator sprawdza dowody, Rewizja poprawia wynik albo
    zostawia go bez zmian, gdy krytyka jest nieuzasadniona, a Dziennik
    epistemiczny zapisuje pierwotne twierdzenie, ocenę, dowody, poprawki
    i poziom niepewności. Bramka działania blokuje wyniki, które nie
    przeszły cyklu.
    """

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)
        self.generator = ClaimGenerator(state, contract=contract)
        self.critic = ClaimCritic(state, contract=contract)
        self.cycle_critic = CycleCritic(state, contract=contract)
        self.verifier = ClaimVerifier(state, contract=contract)
        self.revision_engine = RevisionEngine(state, contract=contract)

    def _action_gate(self, claims, critiques, verifications, revisions, meta_assessment,
                     qpy_control=None, prediction_error=None):
        reasons = []
        gate = ACTION_ALLOW
        # Kluczowe twierdzenie działania: rekomendowany wariant ewolucji.
        evolution = [
            (c, v, r) for c, v, r in zip(claims, verifications, revisions)
            if c.get("kind") == "evolution_variant"
            and (c.get("payload") or {}).get("parameters", {}).get("recommended") is True
        ]
        if not evolution:
            evolution = [
                (c, v, r) for c, v, r in zip(claims, verifications, revisions)
                if c.get("kind") == "evolution_variant"
            ][:1]
        for claim, verification, revision_result in evolution:
            verdict = verification.get("verdict")
            if verdict == VERDICT_REFUTED:
                gate = ACTION_BLOCK
                reasons.append("rekomendowany wariant ewolucji został odrzucony przez weryfikator")
            elif verdict == VERDICT_INCONCLUSIVE:
                gate = ACTION_BLOCK
                reasons.append("rekomendowany wariant ewolucji nie ma rozstrzygających dowodów")
            elif verdict == VERDICT_PARTIALLY and gate == ACTION_ALLOW:
                gate = ACTION_CAUTION
                reasons.append("rekomendowany wariant jest tylko częściowo wsparty dowodami")
        critical = [
            c for critique in critiques for c in critique.get("local_critiques", [])
            if c.get("severity") == "critical"
        ]
        refuted = [v for v in verifications if v.get("verdict") == VERDICT_REFUTED]
        if critical and refuted and gate == ACTION_ALLOW:
            gate = ACTION_CAUTION
            reasons.append("krytyk wykrył krytyczne kontrprzykłady; działanie wymaga ostrożności i poprawek")
        quality = float((meta_assessment or {}).get("quality_score", 0.0))
        if quality < 0.35:
            gate = ACTION_BLOCK
            reasons.append(f"meta-ocena jakości cyklu jest zbyt niska ({quality})")
        elif quality < 0.55 and gate == ACTION_ALLOW:
            gate = ACTION_CAUTION
            reasons.append(f"meta-ocena jakości cyklu wymaga ostrożności ({quality})")
        if qpy_control:
            control = qpy_control.get("control") or {}
            qpy_gate = control.get("action_gate")
            if qpy_gate == ACTION_BLOCK:
                gate = ACTION_BLOCK
                reasons.append("program QPY blokuje działanie (Gate/Field)")
            elif qpy_gate == ACTION_CAUTION and gate == ACTION_ALLOW:
                gate = ACTION_CAUTION
                reasons.append("program QPY wymaga ostrożności (Gate/Field)")
        if prediction_error:
            mae = float(prediction_error.get("mae", 0.0) or 0.0)
            if mae >= 0.35 and gate == ACTION_ALLOW:
                gate = ACTION_CAUTION
                reasons.append(f"historyczny błąd predykcji MAE={mae} obniża pewność kolejnych cykli")
        if not reasons:
            reasons.append("wynik przeszedł cykl samokrytyki i może trafić do działania")
        return {
            "gate": gate,
            "allow_action": gate in (ACTION_ALLOW, ACTION_CAUTION),
            "blocked": gate == ACTION_BLOCK,
            "reasons": reasons,
            "principle": SELF_CRITICAL_PRINCIPLE,
        }

    def run(self, projection=None, forecast=None, retrospection=None, network_summary=None,
            input_signals=None, rings=None, entropy=None, backend_comparison=None,
            extra_claims=None, qpy_control=None, prediction_error=None,
            register_responsibility=False):
        ensure_qbrain_state(self.state, contract=self.contract)
        claims = self.generator.generate(
            projection=projection, forecast=forecast, retrospection=retrospection,
            network_summary=network_summary, input_signals=input_signals, rings=rings,
            entropy=entropy, backend_comparison=backend_comparison, extra_claims=extra_claims)
        registration = self.generator.add_to_sci(claims)
        all_claims = registration.get("registered", []) + registration.get("local", [])
        critiques = self.critic.critique_all(all_claims)
        verifications = self.verifier.verify_all(all_claims, projection=projection, retrospection=retrospection)
        revisions = self.revision_engine.revise_all(
            all_claims, critiques, verifications, register_responsibility=register_responsibility)
        meta_assessment = self.cycle_critic.meta_assess(
            all_claims, critiques, verifications, revisions, rings=rings, prediction_error=prediction_error)
        action_gate = self._action_gate(
            all_claims, critiques, verifications, revisions, meta_assessment,
            qpy_control=qpy_control, prediction_error=prediction_error)
        verdict_counts = {}
        for verification in verifications:
            verdict_counts[verification.get("verdict")] = verdict_counts.get(verification.get("verdict"), 0) + 1
        ring_analysis = {
            "ring_a": [v.get("ring_a_analysis") for v in verifications if v.get("ring_a_analysis")],
            "ring_b": [v.get("ring_b_consequences") for v in verifications if v.get("ring_b_consequences")],
            "sphere_integration": "Kula centralna integruje historię Pierścienia A, teraźniejszość i scenariusze Pierścienia B; moduł krytyczny kontroluje jakość całego procesu.",
        }
        self_criticism = next(
            (v.get("self_criticism_sentence") for v in verifications if v.get("self_criticism_sentence")),
            "Samokrytyka: Q-BRAIN nie ufa samemu sobie — wynik przechodzi krytykę, weryfikację i rewizję, zanim stanie się działaniem.",
        )
        report = {
            "ok": True,
            "self_critical_engine": {
                "principle": SELF_CRITICAL_PRINCIPLE,
                "cycle": ["Generator", "Krytyk", "Weryfikator dowodów", "Silnik rewizji", "Dziennik epistemiczny"],
                "metaseed_sci_engine": "sci.py (SCI METASeed) wywoływany przez generator/krytyka/weryfikatora",
                "action_gate": action_gate,
            },
            "cycle": ["generowanie twierdzeń", "krytykowanie twierdzeń", "weryfikacja dowodów", "rewizja i dziennik epistemiczny"],
            "claims_generated": len(all_claims),
            "claims_registered_in_sci": len(registration.get("registered", [])),
            "claims_local": len(registration.get("local", [])),
            "verdict_counts": verdict_counts,
            "claims": all_claims,
            "critiques": critiques,
            "verifications": verifications,
            "revisions": revisions,
            "meta_assessment": meta_assessment,
            "action_gate": action_gate,
            "ring_analysis": ring_analysis,
            "prediction_error_calibration": copy.deepcopy(prediction_error or {}),
            "epistemic_journal": self.revision_engine.journal.summary(),
            "shared_epistemic_journal": self.revision_engine.journal.shared_view(limit=20),
            "self_criticism_sentence": self_criticism,
            "epistemic_policy": (
                "Fakty zaobserwowane, predykcje, hipotezy, symulacje i kontrfaktyki "
                "są rozdzielone we wszystkich warstwach pamięci i metapoznania."
            ),
        }
        self.state["qbrain"]["last_metacognition"] = {
            "timestamp": _now_iso(),
            "generation": int(self.state.get("generation", 0)),
            "claims_generated": report["claims_generated"],
            "verdict_counts": verdict_counts,
            "self_criticism_sentence": self_criticism,
            "action_gate": action_gate,
            "meta_assessment": meta_assessment,
        }
        self.state["qbrain"].setdefault("self_critical", {})["last_action_gate"] = action_gate
        return report


def run_metacognition_cycle(state, projection=None, forecast=None, retrospection=None,
                            network_summary=None, contract=None, register_responsibility=False,
                            input_signals=None, rings=None, entropy=None,
                            backend_comparison=None, extra_claims=None,
                            qpy_control=None, prediction_error=None):
    """Pełny cykl metapoznawczy: generator -> krytyk -> weryfikator -> rewizja.

    Cykl zapisuje dziennik epistemiczny w stanie Q-BRAIN. Twierdzenia SCI
    przechodzą krytykę i weryfikację SCI; istotne rewizje (odrzucenia) mogą
    zostać zarejestrowane w księdze odpowiedzialności.
    """
    return SelfCriticalEngine(state, contract=contract).run(
        projection=projection, forecast=forecast, retrospection=retrospection,
        network_summary=network_summary, input_signals=input_signals, rings=rings,
        entropy=entropy, backend_comparison=backend_comparison, extra_claims=extra_claims,
        qpy_control=qpy_control, prediction_error=prediction_error,
        register_responsibility=register_responsibility)


def epistemic_journal_view(state, limit=80, contract=None):
    journal = EpistemicJournal(state, contract=contract)
    return {"ok": True, "summary": journal.summary(), "entries": journal.entries(limit=limit)}


__all__ = [
    "EpistemicJournal", "RevisionEngine", "SelfCriticalEngine", "run_metacognition_cycle",
    "epistemic_journal_view", "SELF_CRITICAL_PRINCIPLE",
    "ACTION_ALLOW", "ACTION_CAUTION", "ACTION_BLOCK",
]
