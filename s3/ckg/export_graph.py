#!/usr/bin/env python3
"""
Knowledge Graph Exporter & Query CLI for ESP32-S3 Ambilight & Lighting Ecosystem.
Translates ckg/graph.json into Mermaid, Graphviz DOT, Cytoscape JSON, and validates schema integrity.
"""

import argparse
import json
import os
import sys
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
GRAPH_PATH = BASE_DIR / "graph.json"
SCHEMA_PATH = BASE_DIR / "schema.json"

DOMAIN_COLORS = {
    "HARDWARE": "#ef4444",        # Red / Amber
    "FIRMWARE": "#3b82f6",        # Blue
    "WEB_STUDIO": "#10b981",       # Emerald Green
    "COMPANION": "#8b5cf6",        # Purple
    "PROTOCOLS": "#f59e0b",        # Amber
    "STATE_AND_CONFIG": "#06b6d4"  # Cyan
}

def load_graph():
    if not GRAPH_PATH.exists():
        sys.exit(f"Error: Graph file not found at {GRAPH_PATH}")
    with open(GRAPH_PATH, "r", encoding="utf-8") as f:
        return json.load(f)

def validate_graph(graph):
    errors = []
    nodes = graph.get("nodes", [])
    edges = graph.get("edges", [])
    domains = graph.get("domains", [])
    
    node_ids = set()
    for idx, node in enumerate(nodes):
        nid = node.get("id")
        if not nid:
            errors.append(f"Node at index {idx} missing 'id'")
        elif nid in node_ids:
            errors.append(f"Duplicate node id '{nid}'")
        else:
            node_ids.add(nid)
            
        domain = node.get("domain")
        if domain not in domains:
            errors.append(f"Node '{nid}' domain '{domain}' not in declared domains")

    for idx, edge in enumerate(edges):
        src = edge.get("source")
        tgt = edge.get("target")
        rel = edge.get("relation")
        if not src or src not in node_ids:
            errors.append(f"Edge {idx} invalid source: '{src}'")
        if not tgt or tgt not in node_ids:
            errors.append(f"Edge {idx} invalid target: '{tgt}'")
        if not rel:
            errors.append(f"Edge {idx} missing 'relation'")

    return errors

def sanitize_id(node_id):
    return node_id.replace(":", "_").replace("-", "_").replace(".", "_")

def to_mermaid(graph):
    lines = [
        "%% ESP32-S3 WLED Knowledge Graph",
        "flowchart TB",
        "  %% Subgraphs by Domain"
    ]
    
    nodes_by_domain = {}
    for node in graph.get("nodes", []):
        d = node.get("domain", "OTHER")
        nodes_by_domain.setdefault(d, []).append(node)

    for domain, domain_nodes in nodes_by_domain.items():
        dom_id = sanitize_id(domain)
        lines.append(f"  subgraph {dom_id}[\"Domain: {domain}\"]")
        for n in domain_nodes:
            sid = sanitize_id(n["id"])
            label = n.get("label", n["id"]).replace('"', "'")
            ntype = n.get("type", "")
            lines.append(f"    {sid}[\"<b>{label}</b><br/><small>({ntype})</small>\"]")
        lines.append("  end")

    lines.append("\n  %% Relationships")
    for edge in graph.get("edges", []):
        s = sanitize_id(edge["source"])
        t = sanitize_id(edge["target"])
        rel = edge.get("relation", "").replace("_", " ")
        port = f" [{edge['port']}]" if edge.get("port") else ""
        lines.append(f"  {s} -->|\"{rel}{port}\"| {t}")

    lines.append("\n  %% Domain Styling Classes")
    lines.append("  classDef HARDWARE fill:#fee2e2,stroke:#ef4444,stroke-width:2px,color:#991b1b;")
    lines.append("  classDef FIRMWARE fill:#dbeafe,stroke:#3b82f6,stroke-width:2px,color:#1e40af;")
    lines.append("  classDef WEB_STUDIO fill:#d1fae5,stroke:#10b981,stroke-width:2px,color:#065f46;")
    lines.append("  classDef COMPANION fill:#ede9fe,stroke:#8b5cf6,stroke-width:2px,color:#5b21b6;")
    lines.append("  classDef PROTOCOLS fill:#fef3c7,stroke:#f59e0b,stroke-width:2px,color:#92400e;")
    lines.append("  classDef STATE_AND_CONFIG fill:#cffafe,stroke:#06b6d4,stroke-width:2px,color:#155e75;")

    for node in graph.get("nodes", []):
        sid = sanitize_id(node["id"])
        dom = node.get("domain", "")
        if dom in DOMAIN_COLORS:
            lines.append(f"  class {sid} {dom};")

    return "\n".join(lines)

def to_dot(graph):
    lines = [
        "digraph ESP32_S3_CKG {",
        "  graph [rankdir=LR, bgcolor=\"#0f172a\", fontname=\"Helvetica,Arial,sans-serif\", compound=true];",
        "  node [shape=box, style=\"rounded,filled\", fontname=\"Helvetica,Arial,sans-serif\", fontsize=10];",
        "  edge [fontname=\"Helvetica,Arial,sans-serif\", fontsize=8, color=\"#64748b\", fontcolor=\"#94a3b8\"];",
        ""
    ]

    nodes_by_domain = {}
    for node in graph.get("nodes", []):
        d = node.get("domain", "OTHER")
        nodes_by_domain.setdefault(d, []).append(node)

    for idx, (domain, domain_nodes) in enumerate(nodes_by_domain.items()):
        color = DOMAIN_COLORS.get(domain, "#94a3b8")
        lines.append(f"  subgraph cluster_{idx} {{")
        lines.append(f"    label=\"{domain}\";")
        lines.append(f"    style=\"rounded,dashed\";")
        lines.append(f"    color=\"{color}\";")
        lines.append(f"    fontcolor=\"{color}\";")
        lines.append(f"    bgcolor=\"#1e293b55\";")

        for n in domain_nodes:
            sid = sanitize_id(n["id"])
            lbl = f"{n.get('label', n['id'])}\\n[{n.get('type', '')}]"
            lines.append(f"    {sid} [label=\"{lbl}\", fillcolor=\"#1e293b\", fontcolor=\"#f8fafc\", color=\"{color}\"];")
        lines.append("  }\n")

    for edge in graph.get("edges", []):
        s = sanitize_id(edge["source"])
        t = sanitize_id(edge["target"])
        rel = edge.get("relation", "")
        port = f"\\n({edge['port']})" if edge.get("port") else ""
        lines.append(f"  {s} -> {t} [label=\"{rel}{port}\"];")

    lines.append("}")
    return "\n".join(lines)

def to_cytoscape(graph):
    elements = []
    for node in graph.get("nodes", []):
        elements.append({
            "data": {
                "id": node["id"],
                "label": node.get("label", node["id"]),
                "domain": node.get("domain"),
                "type": node.get("type"),
                "file": node.get("file"),
                "lines": node.get("lines"),
                "description": node.get("description"),
                "properties": node.get("properties", {})
            }
        })
    for idx, edge in enumerate(graph.get("edges", [])):
        elements.append({
            "data": {
                "id": f"e{idx}_{sanitize_id(edge['source'])}_to_{sanitize_id(edge['target'])}",
                "source": edge["source"],
                "target": edge["target"],
                "relation": edge.get("relation"),
                "port": edge.get("port"),
                "description": edge.get("description")
            }
        })
    return json.dumps({"elements": elements}, indent=2)

def query_node(graph, query_str):
    q = query_str.lower()
    matches = [n for n in graph.get("nodes", []) if q in n["id"].lower() or q in n.get("label", "").lower() or q == n.get("domain", "").lower()]
    if not matches:
        print(f"No nodes matching query: '{query_str}'")
        return

    print(f"\nFound {len(matches)} matching node(s):")
    print("=" * 60)
    for n in matches:
        nid = n["id"]
        print(f"\n[NODE] {n.get('label')} ({nid})")
        print(f"  Domain:      {n.get('domain')}")
        print(f"  Type:        {n.get('type')}")
        print(f"  Source File: {n.get('file')} (Lines {n.get('lines')})")
        print(f"  Description: {n.get('description')}")
        if n.get("properties"):
            print(f"  Properties:  {json.dumps(n.get('properties'))}")

        out_edges = [e for e in graph.get("edges", []) if e["source"] == nid]
        in_edges = [e for e in graph.get("edges", []) if e["target"] == nid]

        if out_edges:
            print("  Outgoing Connections:")
            for e in out_edges:
                port = f" [via {e['port']}]" if e.get("port") else ""
                print(f"    ──({e.get('relation')}{port})──> {e['target']}")
        if in_edges:
            print("  Incoming Connections:")
            for e in in_edges:
                port = f" [via {e['port']}]" if e.get("port") else ""
                print(f"    <──({e.get('relation')}{port})── {e['source']}")

def main():
    parser = argparse.ArgumentParser(description="ESP32-S3 WLED Knowledge Graph Tool")
    parser.add_argument("--format", choices=["mermaid", "dot", "cytoscape", "summary"], default="summary",
                        help="Output format to standard output")
    parser.add_argument("--query", "-q", help="Search and inspect node by ID, label, or domain")
    parser.add_argument("--validate", action="store_true", help="Validate schema and referential integrity")
    parser.add_argument("--export-all", action="store_true", help="Export graph.mmd, graph.dot, and graph.cyto.json in ckg/")
    args = parser.parse_args()

    graph = load_graph()

    if args.validate or args.format == "summary":
        errors = validate_graph(graph)
        if errors:
            print(f"Validation FAILED with {len(errors)} error(s):")
            for err in errors:
                print(f"  - {err}")
            sys.exit(1)
        elif args.validate:
            print(f"Validation PASSED: {len(graph['nodes'])} nodes, {len(graph['edges'])} edges, {len(graph['domains'])} domains.")
            return

    if args.query:
        query_node(graph, args.query)
        return

    if args.export_all:
        mmd_content = to_mermaid(graph)
        dot_content = to_dot(graph)
        cyto_content = to_cytoscape(graph)

        (BASE_DIR / "graph.mmd").write_text(mmd_content, encoding="utf-8")
        (BASE_DIR / "graph.dot").write_text(dot_content, encoding="utf-8")
        (BASE_DIR / "graph.cyto.json").write_text(cyto_content, encoding="utf-8")
        print(f"Exported all formats to {BASE_DIR}:")
        print(f"  ✓ {BASE_DIR / 'graph.mmd'} (Mermaid)")
        print(f"  ✓ {BASE_DIR / 'graph.dot'} (Graphviz)")
        print(f"  ✓ {BASE_DIR / 'graph.cyto.json'} (Cytoscape JSON)")
        return

    if args.format == "mermaid":
        print(to_mermaid(graph))
    elif args.format == "dot":
        print(to_dot(graph))
    elif args.format == "cytoscape":
        print(to_cytoscape(graph))
    else:
        print(f"ESP32-S3 WLED Code Knowledge Graph")
        print(f"-----------------------------------")
        print(f"Title:       {graph.get('metadata', {}).get('title')}")
        print(f"Version:     {graph.get('metadata', {}).get('version')}")
        print(f"Nodes:       {len(graph.get('nodes', []))}")
        print(f"Edges:       {len(graph.get('edges', []))}")
        print(f"Domains ({len(graph.get('domains', []))}): {', '.join(graph.get('domains', []))}")
        print("\nDomain Node Counts:")
        counts = {}
        for n in graph.get("nodes", []):
            d = n.get("domain", "OTHER")
            counts[d] = counts.get(d, 0) + 1
        for d, count in sorted(counts.items()):
            print(f"  - {d:18}: {count} nodes")

if __name__ == "__main__":
    main()
