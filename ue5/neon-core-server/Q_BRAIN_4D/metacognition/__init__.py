"""Metapoznanie Q-BRAIN 4D: generator, krytyk, weryfikator, rewizja, dziennik epistemiczny."""

from .critic import ClaimCritic, critique_claims
from .generator import SCI_SUPPORTED_KINDS, ClaimGenerator, generate_claims
from .revision import EpistemicJournal, RevisionEngine, epistemic_journal_view, run_metacognition_cycle
from .verifier import ClaimVerifier, verify_claims

__all__ = [
    "ClaimCritic", "critique_claims", "SCI_SUPPORTED_KINDS", "ClaimGenerator",
    "generate_claims", "EpistemicJournal", "RevisionEngine",
    "epistemic_journal_view", "run_metacognition_cycle", "ClaimVerifier",
    "verify_claims",
]
