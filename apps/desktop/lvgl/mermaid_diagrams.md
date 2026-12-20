# Verse Mermaid support matrix

This page is the source-of-truth syntax boundary for the native C17 renderer.
The code block always retains the input source. A recognized diagram is shown
only when its parser accepts the entire bounded source; malformed or unsupported
syntax remains visible with a diagnostic.

| Diagram | Supported first-stage syntax |
| --- | --- |
| `flowchart` / `graph` | LR/RL/TB/TD/BT, nodes, basic shapes, edges, labels, subgraphs, groups, direction, classDef/class/style/linkStyle, local theme palette and color variables |
| `sequenceDiagram` | participants, messages, activation, notes, basic combined fragments |
| `classDiagram` | classes, members, notes, visibility, basic relationships and direction |
| `stateDiagram` / `stateDiagram-v2` | states, initial/final, transitions, labels and direction |
| `erDiagram` | entities, attributes, keys, aliases, relationships and cardinalities |
| `gantt` | title, dateFormat, axisFormat, sections, task IDs, explicit dates, durations, after, active/done/crit/milestone |
| `journey` | title, sections, task actor lists and scores 1–5 |
| `mindmap` | indentation-based node trees and basic shapes |
| `timeline` | title, sections, periods and event bullets |
| `quadrantChart` | title, axes, quadrant labels and points with coordinates |
| `gitGraph` | commit, branch, checkout, merge, cherry-pick, labels and lane layout |
| `pie` | title, showData, labeled finite nonnegative slices |

This is a bounded Mermaid compatibility layer, not the upstream JavaScript
project or a promise for every Mermaid version, extension, directive, or syntax
form. Text is rendered by LVGL labels; SVG is restricted to bounded geometry.
Versioned boundaries and unsupported syntax must be extended with fixtures
before enabling them in the dispatcher.
