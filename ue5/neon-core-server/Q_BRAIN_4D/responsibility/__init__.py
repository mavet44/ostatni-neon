"""Odpowiedzialność Q-BRAIN 4D: śledzenie konsekwencji decyzji w księdze."""

from .consequence_tracker import ConsequenceTracker, consequence_report, expected_effects_from_projection

__all__ = ["ConsequenceTracker", "consequence_report", "expected_effects_from_projection"]
