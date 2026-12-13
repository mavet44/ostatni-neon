"""Geometria Q-BRAIN 4D: kula obliczeniowa, pierścienie czasowe, węzły QPY."""

from .rings import OrbitRing, TemporalRing, orbits_for_node, prospective_ring, retrospective_ring, rings_for_region, rings_state
from .spatial_nodes import SpatialEdge, SpatialNode, edges_from_qpy, nearest_nodes, nodes_from_qpy, nodes_from_state, qpy_conflicts, spatial_graph
from .sphere import CognitiveSphere, build_sphere, sphere_from_state

__all__ = [
    "CognitiveSphere", "build_sphere", "sphere_from_state", "TemporalRing",
    "retrospective_ring", "prospective_ring", "rings_state", "OrbitRing",
    "orbits_for_node", "rings_for_region", "SpatialNode", "SpatialEdge",
    "nodes_from_state", "nodes_from_qpy", "edges_from_qpy", "spatial_graph",
    "nearest_nodes", "qpy_conflicts",
]
