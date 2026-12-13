"""Pakiet core Q-BRAIN 4D: jądro, silnik stanu i układ współrzędnych."""

from .brain_core import PACKAGE_STRUCTURE, QBRAINCore, admin_text, cognitive_cycle, package_info
from .coordinate_system import (
    FUNDAMENTAL_PRINCIPLE,
    MODEL_DEFINITION,
    MODEL_NAME,
    MODEL_RELEASE,
    MODEL_VERSION,
    SCIENTIFIC_STATUS,
    VERSION_PLAN,
    Coordinate4D,
    TimeStepParameters,
    coordinate_model,
    merge_contract,
    region_position,
    temporal_coordinate,
)
from .state_engine import (
    WorldState4D,
    calculate_metrics,
    ensure_qbrain_state,
    projection_summary,
    record_analysis,
    record_deed_event,
    record_projection_decision,
    record_snapshot,
    snapshot_world,
    state_fingerprint,
)

__all__ = [
    "QBRAINCore", "admin_text", "cognitive_cycle", "package_info",
    "PACKAGE_STRUCTURE", "MODEL_NAME", "MODEL_VERSION", "MODEL_RELEASE",
    "MODEL_DEFINITION", "FUNDAMENTAL_PRINCIPLE", "SCIENTIFIC_STATUS",
    "VERSION_PLAN", "Coordinate4D", "TimeStepParameters", "coordinate_model",
    "merge_contract", "region_position", "temporal_coordinate", "WorldState4D",
    "calculate_metrics", "ensure_qbrain_state", "projection_summary",
    "record_analysis", "record_deed_event", "record_projection_decision",
    "record_snapshot", "snapshot_world", "state_fingerprint",
]
