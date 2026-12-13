"""Pamięć Q-BRAIN 4D: krótko-, długo-, przestrzenna, epizodyczna i kontrfaktyczna.

Wszystkie warstwy pamięci rozdzielają fakty zaobserwowane od predykcji,
hipotez, symulacji i scenariuszy kontrfaktycznych (statusy epistemiczne).
"""

from ..core.state_engine import ensure_qbrain_state
from .episodic_memory import CounterfactualMemory, Episode, EpisodicMemory, episodic_memory_view
from .long_term import LongTermMemory, long_term_view
from .short_term import ShortTermMemory, observe_world, short_term_view
from .spatial_memory import SpatialMemory, spatial_memory_view


def ensure_memory_state(state, contract=None):
    """Zapewnia gałąź pamięci Q-BRAIN w stanie świata."""
    ensure_qbrain_state(state, contract=contract)
    return state["qbrain"]["memory"]


def memory_summary(state, contract=None):
    """Podsumowanie wszystkich warstw pamięci."""
    return {
        "short_term": ShortTermMemory(state, contract=contract).summary(),
        "long_term": LongTermMemory(state, contract=contract).summary(),
        "spatial": SpatialMemory(state, contract=contract).summary(),
        "episodic": EpisodicMemory(state, contract=contract).summary(),
        "counterfactual": CounterfactualMemory(state, contract=contract).summary(),
    }


__all__ = [
    "CounterfactualMemory", "Episode", "EpisodicMemory", "episodic_memory_view",
    "LongTermMemory", "long_term_view", "ShortTermMemory", "observe_world",
    "short_term_view", "SpatialMemory", "spatial_memory_view",
    "ensure_memory_state", "memory_summary",
]
