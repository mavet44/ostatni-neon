"""Geometria Q-BRAIN 4D: kula, pierścienie, siatka Plancka i język QPY."""

from .qpy_control import (
    OBJECT_CLASSES,
    QPY_OBJECT_TABLE,
    QPY_OBJECT_TYPES,
    QPY_STAGE_ORDER,
    Field,
    Gate,
    Link,
    Node,
    QPYObject,
    QPYProgram,
    Ring,
    Sphere,
    TimeNode,
    Vector,
    build_qpy_control_program,
    program_from_qpy_state,
    qpy_control_context,
    qpy_control_summary,
)
from .rings import OrbitRing, TemporalRing, orbits_for_node, prospective_ring, retrospective_ring, rings_for_region, rings_state
from .spatial_nodes import (
    SpatialEdge,
    SpatialNode,
    adaptive_planck_density,
    edges_from_qpy,
    nearest_nodes,
    nodes_from_qpy,
    nodes_from_state,
    planck_grid_edges,
    planck_grid_nodes,
    planck_neuron_grid,
    qpy_conflicts,
    spatial_graph,
)
from .sphere import CognitiveSphere, build_sphere, sphere_from_state

__all__ = [
    "CognitiveSphere", "build_sphere", "sphere_from_state", "TemporalRing",
    "retrospective_ring", "prospective_ring", "rings_state", "OrbitRing",
    "orbits_for_node", "rings_for_region", "SpatialNode", "SpatialEdge",
    "nodes_from_state", "nodes_from_qpy", "edges_from_qpy", "spatial_graph",
    "nearest_nodes", "qpy_conflicts", "adaptive_planck_density", "planck_grid_nodes",
    "planck_grid_edges", "planck_neuron_grid",
    "QPY_OBJECT_TABLE", "QPY_OBJECT_TYPES", "QPY_STAGE_ORDER", "OBJECT_CLASSES",
    "QPYObject", "Sphere", "Node", "Link", "Ring", "Vector", "Gate", "Field", "TimeNode",
    "QPYProgram", "build_qpy_control_program", "program_from_qpy_state",
    "qpy_control_context", "qpy_control_summary",
]
