#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Archipelag Meta Universum — wyspy, morze, porty, trasy morskie i mosty.

Decyzja Wiktora (2026-12-13): świat Last Neon to archipelag wielu wysp,
nie jedna wyspa ze wszystkimi miastami. 19 regionów Polski leży na
7 wyspach rozdzielonych morzem. Podróże między wyspami: łodzie/statki
z portów (trasy morskie), mosty między bliskimi wyspami oraz portale
NEON-a jako rzadka, magiczna alternatywa.

Migracje stworzeń: gatunki lądowe przemieszczają się między wyspami
tylko drogą morską (trasa morska), mostem albo portalem NEON-a.
Kruki runiczne (cecha „lot”) latają nad morzem bezpośrednio.

Skala: archipelag mieści się w świecie 7,5 x 7,5 km; zwiedzenie
wszystkich wysp (ląd + przeprawy) zajmuje ok. 5 godzin gry.
Sejsmika bez zmian: Kraków, Warszawa, Gdańsk, Katowice, Rzeszów;
Bielsko-Biała i Wrocław zawsze bezpieczne (niezmiennik rdzenia).
"""

ARCHIPELAGO_VERSION = 1

ISLANDS = [
    {
        "id": "South",
        "name_pl": "Wyspa Południowa",
        "character": "Góry południa: Beskidy, Tatry i Bieszczady; miasta w dolinach, klify nad morzem.",
        "regions": ["BielskoBiala", "Katowice", "Krakow", "Rzeszow"],
        "coast": {"beaches": "kamieniste zatoki", "cliffs": True, "bays": 3},
    },
    {
        "id": "Central",
        "name_pl": "Wyspa Centralna",
        "character": "Neonowe serce archipelagu: Warszawa i Łódź, niziny i ruiny przemysłowe.",
        "regions": ["Warszawa", "Lodz"],
        "coast": {"beaches": "piaszczyste", "cliffs": False, "bays": 2},
    },
    {
        "id": "West",
        "name_pl": "Wyspa Zachodnia",
        "character": "Dolina Odry i Warty: Wrocław, Poznań, lasy lubuskie; bezpieczne wody zachodu.",
        "regions": ["Wroclaw", "Poznan", "Opole", "GorzowWielkopolski", "ZielonaGora"],
        "coast": {"beaches": "piaszczyste", "cliffs": False, "bays": 4},
    },
    {
        "id": "North",
        "name_pl": "Wyspa Północna",
        "character": "Wybrzeże Bałtyku: Gdańsk, Szczecin, Bydgoszcz i Toruń; porty, klify i latarnie.",
        "regions": ["Gdansk", "Szczecin", "Bydgoszcz", "Torun"],
        "coast": {"beaches": "szerokie piaszczyste", "cliffs": True, "bays": 5},
    },
    {
        "id": "Lakes",
        "name_pl": "Wyspa Jezior",
        "character": "Mazury: kraina jezior, zatok i świetlików nad wodą; magia wody.",
        "regions": ["Olsztyn"],
        "coast": {"beaches": "jeziorne", "cliffs": False, "bays": 6},
    },
    {
        "id": "Primeval",
        "name_pl": "Wyspa Puszczy",
        "character": "Puszcza Białowieska: prastary las od brzegu do brzegu, strażnicy-golemy.",
        "regions": ["Bialystok"],
        "coast": {"beaches": "leśne zatoki", "cliffs": False, "bays": 2},
    },
    {
        "id": "East",
        "name_pl": "Wyspa Wschodnia",
        "character": "Wyżyny lubelskie i świętokrzyskie: Lublin i Kielce, trakty wschodu.",
        "regions": ["Lublin", "Kielce"],
        "coast": {"beaches": "piaszczyste", "cliffs": True, "bays": 2},
    },
]

REGION_ISLAND = {}
for _island in ISLANDS:
    for _region in _island["regions"]:
        REGION_ISLAND[_region] = _island["id"]

ISLAND_DISPLAY_PL = {i["id"]: i["name_pl"] for i in ISLANDS}

# Porty: dwa na wyspę (główny + pomocniczy). Łodzie i statki wypływają
# z portów; port jest też miejscem tablic ogłoszeń łowców nagród.
PORTS = [
    {"id": "Port_Krakow", "name_pl": "Port Wawelski — Kraków", "region": "Krakow", "island": "South", "main": True},
    {"id": "Port_Bielsko", "name_pl": "Przystań Beskidzka — Bielsko-Biała", "region": "BielskoBiala", "island": "South", "main": False},
    {"id": "Port_Warszawa", "name_pl": "Port Praski — Warszawa", "region": "Warszawa", "island": "Central", "main": True},
    {"id": "Port_Lodz", "name_pl": "Przystań Fabryczna — Łódź", "region": "Lodz", "island": "Central", "main": False},
    {"id": "Port_Wroclaw", "name_pl": "Port Odrzański — Wrocław", "region": "Wroclaw", "island": "West", "main": True},
    {"id": "Port_Poznan", "name_pl": "Przystań Maltańska — Poznań", "region": "Poznan", "island": "West", "main": False},
    {"id": "Port_Gdansk", "name_pl": "Port Bałtycki — Gdańsk", "region": "Gdansk", "island": "North", "main": True},
    {"id": "Port_Szczecin", "name_pl": "Port Szczeciński", "region": "Szczecin", "island": "North", "main": False},
    {"id": "Port_Olsztyn", "name_pl": "Port Mazurski — Olsztyn", "region": "Olsztyn", "island": "Lakes", "main": True},
    {"id": "Port_Gizycko", "name_pl": "Przystań Giżycka", "region": "Olsztyn", "island": "Lakes", "main": False},
    {"id": "Port_Bialystok", "name_pl": "Przystań Puszczańska — Białystok", "region": "Bialystok", "island": "Primeval", "main": True},
    {"id": "Port_Suwalki", "name_pl": "Przystań Suwalska", "region": "Bialystok", "island": "Primeval", "main": False},
    {"id": "Port_Lublin", "name_pl": "Port Lubelski", "region": "Lublin", "island": "East", "main": True},
    {"id": "Port_Sandomierz", "name_pl": "Przystań Sandomierska — Kielce", "region": "Kielce", "island": "East", "main": False},
]

# Trasy morskie: czas podróży statkiem w minutach gry (łódź gracza jest
# wolniejsza; statek portowy płynie według rozkładu).
SEA_ROUTES = [
    {"id": "Sea_Krakow_Warszawa", "name_pl": "Szlak Wiślany Południe–Centrum", "from_port": "Port_Krakow", "to_port": "Port_Warszawa", "travel_minutes": 35},
    {"id": "Sea_Krakow_Lublin", "name_pl": "Szlak Podkarpacki", "from_port": "Port_Krakow", "to_port": "Port_Lublin", "travel_minutes": 25},
    {"id": "Sea_Bielsko_Wroclaw", "name_pl": "Szlak Beskidzko-Odrzański", "from_port": "Port_Bielsko", "to_port": "Port_Wroclaw", "travel_minutes": 30},
    {"id": "Sea_Wroclaw_Szczecin", "name_pl": "Szlak Odrzański", "from_port": "Port_Wroclaw", "to_port": "Port_Szczecin", "travel_minutes": 40},
    {"id": "Sea_Poznan_Gdansk", "name_pl": "Szlak Wielkopolsko-Bałtycki", "from_port": "Port_Poznan", "to_port": "Port_Gdansk", "travel_minutes": 45},
    {"id": "Sea_Gdansk_Warszawa", "name_pl": "Szlak Bałtyk–Centrum", "from_port": "Port_Gdansk", "to_port": "Port_Warszawa", "travel_minutes": 40},
    {"id": "Sea_Gdansk_Olsztyn", "name_pl": "Szlak Zalewowy", "from_port": "Port_Gdansk", "to_port": "Port_Olsztyn", "travel_minutes": 20},
    {"id": "Sea_Olsztyn_Bialystok", "name_pl": "Szlak Jeziorny", "from_port": "Port_Gizycko", "to_port": "Port_Suwalki", "travel_minutes": 25},
    {"id": "Sea_Warszawa_Bialystok", "name_pl": "Szlak Podlaski", "from_port": "Port_Warszawa", "to_port": "Port_Bialystok", "travel_minutes": 30},
    {"id": "Sea_Warszawa_Lublin", "name_pl": "Szlak Wschodni", "from_port": "Port_Warszawa", "to_port": "Port_Lublin", "travel_minutes": 25},
    {"id": "Sea_Lodz_Wroclaw", "name_pl": "Szlak Centralno-Zachodni", "from_port": "Port_Lodz", "to_port": "Port_Wroclaw", "travel_minutes": 30},
    {"id": "Sea_Lodz_Krakow", "name_pl": "Szlak Centralno-Południowy", "from_port": "Port_Lodz", "to_port": "Port_Krakow", "travel_minutes": 35},
    {"id": "Sea_Sandomierz_Krakow", "name_pl": "Szlak Sandomierski", "from_port": "Port_Sandomierz", "to_port": "Port_Krakow", "travel_minutes": 20},
    {"id": "Sea_Szczecin_Gdansk", "name_pl": "Szlak Bałtycki Zachód–Wschód", "from_port": "Port_Szczecin", "to_port": "Port_Gdansk", "travel_minutes": 50},
]

# Mosty między bliskimi wyspami (przejście piesze/pojazdem nad cieśniną).
BRIDGES = [
    {"id": "Bridge_Poznan_Torun", "name_pl": "Most Kujawski — Poznań ↔ Toruń", "from_region": "Poznan", "to_region": "Torun", "travel_minutes": 8},
    {"id": "Bridge_Lodz_Kielce", "name_pl": "Most Świętokrzyski — Łódź ↔ Kielce", "from_region": "Lodz", "to_region": "Kielce", "travel_minutes": 8},
    {"id": "Bridge_Krakow_Kielce", "name_pl": "Most Małopolski — Kraków ↔ Kielce", "from_region": "Krakow", "to_region": "Kielce", "travel_minutes": 7},
    {"id": "Bridge_Gdansk_Olsztyn", "name_pl": "Most Zalewowy — Gdańsk ↔ Olsztyn", "from_region": "Gdansk", "to_region": "Olsztyn", "travel_minutes": 10},
    {"id": "Bridge_Warszawa_Olsztyn", "name_pl": "Most Warmiński — Warszawa ↔ Olsztyn", "from_region": "Warszawa", "to_region": "Olsztyn", "travel_minutes": 12},
]

SEA = {
    "name_pl": "Morze Meta Universum",
    "character": "Morze między wyspami: fale, mgła nad wodą, deszcz i neonowe odbicia; pływanie i nurkowanie, zimno mokrego gracza.",
    "swim": True,
    "dive": True,
    "wet_cold": True,
}

# Trasy portali NEON-a (rzadka alternatywa) — zgodne z rdzeniem.
PORTAL_LINKS = [
    ("BielskoBiala", "Warszawa"),
    ("Gdansk", "Krakow"),
    ("Poznan", "Lublin"),
    ("Szczecin", "Olsztyn"),
]


def island_of(region):
    return REGION_ISLAND.get(region)


def island_display(region_or_island):
    island = REGION_ISLAND.get(region_or_island, region_or_island)
    return ISLAND_DISPLAY_PL.get(island, island)


def ports_of_island(island_id):
    return [p for p in PORTS if p["island"] == island_id]


def _port_region(port_id):
    for port in PORTS:
        if port["id"] == port_id:
            return port["region"]
    return None


def travel_graph():
    """Graf podróży między regionami: krawędzie (sąsiad, tryb, minuty).

    Tryby: sea (trasa morska między portami), bridge (most),
    portal (portal NEON-a). Drogi lądowe wewnątrz wyspy dokłada
    wywołujący (regiony tej samej wyspy łączy ląd).
    """
    graph = {}

    def add(a, b, mode, minutes, label):
        if not a or not b or a == b:
            return
        graph.setdefault(a, []).append({"to": b, "mode": mode, "minutes": minutes, "label": label})
        graph.setdefault(b, []).append({"to": a, "mode": mode, "minutes": minutes, "label": label})

    for route in SEA_ROUTES:
        add(_port_region(route["from_port"]), _port_region(route["to_port"]),
            "sea", route["travel_minutes"], route["name_pl"])
    for bridge in BRIDGES:
        add(bridge["from_region"], bridge["to_region"], "bridge",
            bridge["travel_minutes"], bridge["name_pl"])
    for a, b in PORTAL_LINKS:
        add(a, b, "portal", 1, "Portal NEON-a")
    return graph


def find_route(from_region, to_region, allow_portal=True, can_fly=False):
    """Trasa migracji/podróży między regionami z regułami archipelagu.

    Zwraca dict: feasible, mode (land/sea/bridge/portal/flight/mixed),
    legs [{from,to,mode,minutes,label}], total_minutes, islands.
    Gatunki latające (can_fly) lecą prosto nad morzem.
    """
    if from_region == to_region:
        return {"feasible": True, "mode": "land", "legs": [], "total_minutes": 0,
                "islands": [island_of(from_region)]}
    if can_fly:
        return {"feasible": True, "mode": "flight",
                "legs": [{"from": from_region, "to": to_region, "mode": "flight",
                          "minutes": 15, "label": "Lot nad morzem"}],
                "total_minutes": 15,
                "islands": [island_of(from_region), island_of(to_region)]}
    if island_of(from_region) and island_of(from_region) == island_of(to_region):
        return {"feasible": True, "mode": "land",
                "legs": [{"from": from_region, "to": to_region, "mode": "land",
                          "minutes": 20, "label": "Droga lądowa wyspy"}],
                "total_minutes": 20, "islands": [island_of(from_region)]}

    graph = travel_graph()
    # Ląd wewnątrz wyspy: regiony tej samej wyspy są połączone drogami.
    for island in ISLANDS:
        regs = island["regions"]
        for a in regs:
            for b in regs:
                if a < b:
                    graph.setdefault(a, []).append({"to": b, "mode": "land", "minutes": 20, "label": "Droga lądowa wyspy"})
                    graph.setdefault(b, []).append({"to": a, "mode": "land", "minutes": 20, "label": "Droga lądowa wyspy"})

    # Dijkstra po czasie podróży.
    import heapq
    dist = {from_region: 0}
    prev = {}
    heap = [(0, from_region)]
    while heap:
        cost, node = heapq.heappop(heap)
        if node == to_region:
            break
        if cost > dist.get(node, 1 << 30):
            continue
        for edge in graph.get(node, []):
            if edge["mode"] == "portal" and not allow_portal:
                continue
            nxt = edge["to"]
            new_cost = cost + edge["minutes"]
            if new_cost < dist.get(nxt, 1 << 30):
                dist[nxt] = new_cost
                prev[nxt] = (node, edge)
                heapq.heappush(heap, (new_cost, nxt))
    if to_region not in dist:
        return {"feasible": False, "mode": "none", "legs": [], "total_minutes": None,
                "islands": [island_of(from_region), island_of(to_region)],
                "reason": "Brak trasy morskiej, mostu i portalu między wyspami."}
    legs = []
    node = to_region
    while node != from_region:
        parent, edge = prev[node]
        legs.append({"from": parent, "to": node, "mode": edge["mode"],
                     "minutes": edge["minutes"], "label": edge["label"]})
        node = parent
    legs.reverse()
    modes = {leg["mode"] for leg in legs}
    mode = modes.pop() if len(modes) == 1 else "mixed"
    islands = []
    for leg in legs:
        for reg in (leg["from"], leg["to"]):
            isl = island_of(reg)
            if isl and isl not in islands:
                islands.append(isl)
    return {"feasible": True, "mode": mode, "legs": legs,
            "total_minutes": dist[to_region], "islands": islands}


def species_can_fly(species):
    traits = species.get("traits", []) if isinstance(species, dict) else []
    name = species.get("name", "") if isinstance(species, dict) else ""
    return "lot" in traits or "Kruk" in name


def plan_migrations(species_list, regions, affinity_fn=None):
    """Migracje gatunków zgodne z archipelagiem (do ewolucji i Q-BRAIN).

    Dla każdego gatunku wybiera region docelowy o najwyższej atrakcyjności
    (affinity_fn) osiągalny regułami wysp; lądowe gatunki płyną trasą
    morską/mostem/portalem, latające lecą. Zwraca listę migracji.
    """
    migrations = []
    for species in species_list or []:
        if not regions:
            continue
        can_fly = species_can_fly(species)
        if affinity_fn is not None:
            ranked = sorted(regions, key=lambda r: affinity_fn(species, r), reverse=True)
        else:
            ranked = list(regions)
        # Region bieżący gatunku (stan świata) albo najlepszy region startowy.
        current_name = species.get("region")
        current = next((r for r in regions if r.get("region") == current_name), ranked[0])
        current_affinity = affinity_fn(species, current) if affinity_fn is not None else 0.0
        target = current
        route = find_route(current["region"], current["region"], can_fly=can_fly)
        for candidate in ranked:
            if candidate["region"] == current["region"]:
                continue
            # Migracja tylko, gdy cel jest wyraźnie atrakcyjniejszy (koszt podróży).
            if affinity_fn is not None and affinity_fn(species, candidate) <= current_affinity * 1.15 + 0.5:
                continue
            # Portal NEON-a to rzadka alternatywa: najpierw morze/mosty/ląd.
            candidate_route = find_route(current["region"], candidate["region"],
                                         allow_portal=False, can_fly=can_fly)
            if not candidate_route["feasible"]:
                candidate_route = find_route(current["region"], candidate["region"],
                                             allow_portal=True, can_fly=can_fly)
            if candidate_route["feasible"]:
                target = candidate
                route = candidate_route
                break
        migrations.append({
            "species": species.get("name"),
            "from_region": current["region"],
            "to_region": target["region"],
            "from_island": island_of(current["region"]),
            "to_island": island_of(target["region"]),
            "from_island_pl": island_display(current["region"]),
            "to_island_pl": island_display(target["region"]),
            "mode": route["mode"],
            "route": route["legs"],
            "travel_minutes": route["total_minutes"],
            "can_fly": can_fly,
            "rule": ("Gatunek latający: lot nad morzem." if can_fly else
                     "Gatunek lądowy: tylko trasa morska, most albo portal NEON-a."),
        })
    return migrations


def archipelago_view():
    return {
        "version": ARCHIPELAGO_VERSION,
        "model": "Archipelag Meta Universum — 7 wysp, morze, porty, trasy morskie i mosty",
        "islands": [
            {"id": i["id"], "name_pl": i["name_pl"], "character": i["character"],
             "regions": list(i["regions"]), "coast": dict(i["coast"]),
             "ports": [p["id"] for p in ports_of_island(i["id"])]}
            for i in ISLANDS
        ],
        "region_island": dict(REGION_ISLAND),
        "ports": [dict(p) for p in PORTS],
        "sea_routes": [dict(r) for r in SEA_ROUTES],
        "bridges": [dict(b) for b in BRIDGES],
        "sea": dict(SEA),
        "migration_rule": "Gatunki lądowe między wyspami tylko trasą morską, mostem albo portalem NEON-a; kruki runiczne latają.",
        "exploration_hours": 5,
    }


def ensure_archipelago_state(state):
    """Uzupełnia stan o archipelag i pole island regionów. Zwraca True przy zmianie."""
    changed = False
    view = archipelago_view()
    if state.get("archipelago") != view:
        state["archipelago"] = view
        changed = True
    for region in state.get("regions", []):
        if isinstance(region, dict):
            island = REGION_ISLAND.get(region.get("region"))
            if island and region.get("island") != island:
                region["island"] = island
                changed = True
    return changed


def admin_text(state):
    lines = ["Archipelag Meta Universum — 7 wysp rozdzielonych morzem:"]
    regions = {r.get("region"): r for r in state.get("regions", []) if isinstance(r, dict)}
    for island in ISLANDS:
        names = ", ".join(island["regions"])
        seismic = [r for r in island["regions"]
                   if int(regions.get(r, {}).get("seismic_activity", 0)) > 0]
        seismic_text = f" Sejsmika: {', '.join(seismic)}." if seismic else " Bez sejsmiki."
        ports = ", ".join(p["name_pl"] for p in ports_of_island(island["id"]))
        lines.append(f"- {island['name_pl']} ({island['id']}): {names}.{seismic_text} Porty: {ports}.")
    lines.append(f"Trasy morskie: {len(SEA_ROUTES)}; mosty: {len(BRIDGES)}; portale NEON-a: {len(PORTAL_LINKS)} (rzadka alternatywa).")
    lines.append("Migracje lądowych stworzeń między wyspami tylko morzem, mostem albo portalem; kruki latają. Zwiedzenie archipelagu: ok. 5 godzin.")
    return "\n".join(lines)
