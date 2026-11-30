# Modern UI alpha.3

The Modern layout retains alpha.2's window arrangement and uses the same input
handlers and viewport. Classic remains the default layout. Enable Modern under
the advanced interface settings and reopen the game.

## Icons and indexed colour

The outline icons are derived from [Lucide 0.468.0](https://github.com/lucide-icons/lucide/tree/0.468.0/icons).
The checked-in strokes approximate the SVG curves on a quarter-unit grid in a
24 × 24 view box. The game scales and draws them with its existing indexed line
primitive. Unmapped commands, including the directional track pieces, keep
their sprites. The license notices for Lucide and Feather are shipped in
`docs/licenses`.

The palette roles in `src/ui_theme.h` use fixed indices from the existing game
palette. Floating windows use flat fills, a one-pixel company-colour accent in
owned captions, and brighter text in active controls. The layout changes no
world graphics, palette mappings or animation. Custom-rendered windows outside
the migrated directories, vehicle lists, town view, finances and construction
toolbar retain their original rendering.

## Typeface evaluation

Inter 4.001 from the Debian `fonts-inter` package was evaluated externally
under the SIL Open Font License 1.1. Its regular face contained 2,852 mapped
code points. Sample text covered Spanish, Greek and Cyrillic. Arabic, Hebrew,
Japanese and Thai samples required fallback. At 10–20 px the sample
`Construcción · Líneas · £1.000.000` measured roughly 164–328 px in FreeType.
These are face measurements. In-game layout depends on the selected font
provider, zoom and the available fallback.

Inter is optional through the existing custom font settings on builds with a
scalable font provider. Use a locally installed face or a supported font file
via `medium_font` and `small_font` in the config file. The settings can be
cleared to restore the standard OpenTTD faces. The repository does not bundle
Inter or change font loading. The current indexed text colours suppress
shadows on migrated UI surfaces and use secondary tones for metadata.

## Operations centre and alerts (v0.3)

The **Home → Operations centre** entry shows the local company's balance,
income and expenses from the current accounting period, profit, primary
vehicles by type, owned stations and pending issues. The active count includes
vehicles available for operation, including those loading or waiting.
Manually stopped, crashed and in-depot vehicles count as inactive.
**Alerts → Operational alerts** has category and severity filters, entity
details, locate, ignore, and a 90-economy-day snooze. The original news
history remains accessible from Alerts.

| Rule | Evidence |
| --- | --- |
| Station without service | Prior successful pickup, at least 90 calendar days since construction or 90 economy days observed, and both transfer counters at least 120 station rating updates (about 300 simulation days). |
| No orders | A primary company vehicle at least 7 economy days old, available for service, with zero manual orders. |
| Continuing losses | A negative last period and negative current period, after at least three months of the current period and 455 economy days of vehicle age. |
| Useful life exceeded | An available vehicle whose calendar age exceeds the engine's rated maximum age. |
| Stuck vehicle | An available vehicle with orders, zero speed, pathfinder lost and unchanged sampled position for at least 30 economy days. |
| Excess waiting cargo | An established, previously served station with at least 1,000 available units of a rated cargo for at least 30 economy days. |

Vehicle rules exclude manually stopped or crashed vehicles, vehicles in depots,
vehicles on depot orders and loading vehicles. The duration-based rules use
sampled evidence and reset when the evidence disappears or a long sampling gap
occurs. The backlog threshold is a general heuristic. It does not adapt to the
throughput of individual cargo types or deliberately large hubs.

The modern toolbar schedules one read-only pass every five real-time seconds
while the game is active. Opening either operations window also refreshes it.
The pass visits the vehicle and station pools, filters by local ownership and
reads cargo records only for the company's established, previously served
stations. Ordered registries store observations and unique category/entity
keys. The alert window filters and sorts the cached results. Painting only
formats visible rows. No map tile or track segment is scanned.

The registry and suppressions are client-side session state. Ignoring lasts
until the observation drops out of the registry. Snoozed alerts reappear when
their economy date is reached if the issue still exists. Company and game
changes reset the registry. A vanished issue is removed on the next refresh.
There are no corrective commands, savegame changes or network messages.

Unused rail and road segments are deferred. A later implementation could
record last-use events for company-owned track or road chunks and periodically
inspect a bounded candidate set. It should also consider routes, connected
bypasses, emergency access, shared roads and construction activity before
raising an advisory.

## Transport lines (v0.4)

The **Lines** entry opens the company transport line manager. Select a line
to edit its schedule. **Import orders** adopts the entire shared-order chain.
Vehicle groups continue to control fleet organization and autoreplacement
independently of the line. A vehicle can still run individual orders. Assigning
a vehicle with existing orders asks for confirmation. Detaching gives that
vehicle its own copy of the schedule. Deleting the identity leaves the vehicles
and their existing shared orders together.

A line is identified by its native order-list pool ID. Optional metadata on
that list stores the line name, owner, mode and colour. Road lines distinguish
bus and freight service to match the native sharing rules. An empty line keeps
its order list. The native order editor is also available from the manager
when a vehicle is assigned and handles conditional settings, timetables and
other advanced options. The manager can add valid stations, depots, hangars and
waypoints from the map, configure loading and unloading, reorder or delete
orders, and locate a selected destination. The diagram connects scheduled
locations in sequence, with schematic coordinates. It does not trace physical
paths, resolve conditional alternatives or calculate reachability.

Synchronized commands check the executing company, ownership, transport mode,
destination and relevant native order constraints. The last vehicle can leave
without deleting the line. Company takeovers transfer its ownership and
company removal deletes its lines. Removing a destination applies the existing
dummy-order convention even to an unassigned line.

Vehicle profits shown for the current and previous accounting years are sums
for the **current members**. They can include periods outside the line.
Separate gross revenue and costs are not attributed to lines. Capacity sums
the current vehicle units and can include different kinds of cargo. Alert
associations are sampled with the operations centre. A line loss requires a
net decline in sampled profit across at least 90 economy days with the same
membership in one accounting year. When this aggregate alert is present,
individual loss alerts for the same vehicles are omitted. An empty line has
its own advisory. Station alerts can link to multiple lines.

Save version 370 extends the native ORDL table. Earlier OpenTTD and Modern UI
saves load with the usual rules and without line metadata. All saves written
by this build carry the new version and require a compatible Modern UI build,
including saves without any lines. Multiplayer peers need compatible builds
that understand this save version and the line command.

## Territory tools (v0.4.1)

Modern layout adds a bottom-left minimap with the native contour, vehicle,
industry, cargo flow, route, vegetation and ownership views. The yellow corner
markers represent the main camera. Click or drag on the map to move that
camera. The minus and plus buttons and the wheel change only minimap zoom.
Drag the grip at the top-right edge to resize the dock upward or sideways.
Size, fold state, mode and zoom are client settings. The original floating
minimap still provides the extended legends and legend filters.

The map-layer button on the top bar opens the controls for the main view.
A click cycles through the supported states of a layer. Main-view presets
manipulate those layers and leave the minimap mode alone. Reset restores the
listed categories to visible. Custom describes a combination that differs
from the presets. The relief preset exposes native terrain; the true indexed
height contours remain a minimap mode.

Trees, town buildings, industries, company buildings, bridges and catenary
use OpenTTD's native transparency and invisibility rules. These controls
share preferences with the native transparency toolbar. The company building
category also affects structures such as depots. Bridge heads, tunnel mouths
and parts of station grounds obey the native renderer's limits. Surface track
and roads, vehicles, and labels offer visible or hidden states in the main
viewport. Surface hiding substitutes terrain for plain tiles and preserves
crossings, station platforms and mixed infrastructure. Selecting or building
on a tile still uses its original map data.

Highlight stops from the line manager to display markers in the line colour.
The renderer reads at most one schedule and draws markers for its station
destinations. Selecting an order and choosing Locate centres the main camera.
The diagram in the editor describes scheduled destinations. No path tracing
or dimming of unrelated infrastructure is applied. Actual paths depend on
signals, vehicle capabilities, conditional orders and operational state.

Future analytical layers should supply their own data and rendering policy.
The current UI applies native transparency or client flags in the graphics
pipeline. No rules, source data or savegame fields were added for future layers.
