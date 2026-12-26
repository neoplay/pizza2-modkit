/* Editing footpaths and car lanes. The functions change a network on its own, so that a tool can prepare a copy and hand it
   to the document as one step. `kind` is FOOTPATHS (linked both ways, eight directions) or CAR_LANES (linked in driving
   direction, along the grid only). */
#ifndef NETWORK_H
#define NETWORK_H

#include "map.h"

enum { NETWORK_MARGIN = 2, MAX_NODES = 5000 /* the game's search for a way has room for 6000 */ };

Network network_copy(const Network* network);

int network_node_at(const Network* network, int cell); /* index or -1 */
bool network_cell_allowed(const Map* map, int cell);   /* far enough from the edge of the map */
bool network_aligned(const Map* map, int kind, int from, int to);

/* Cell closest to `to` that can be linked with `from`; may be `from` itself. */
int network_snap(const Map* map, int kind, int from, int to);

bool network_linked(const Network* network, int from, int to);

/* Returns the node in the cell. A new one becomes part of the links that pass through the cell. -1 if there is no room. */
int network_add(const Map* map, Network* network, int kind, int cell);

/* False if a node has no free link. */
bool network_link(Network* network, int kind, int from, int to);
void network_unlink(Network* network, int kind, int from, int to);

/* Removes the marked nodes with their links. */
void network_remove(Network* network, const bool* marked);

/* Removes one node. If it only divided a straight link, the link stays. */
void network_dissolve(const Map* map, Network* network, int kind, int node);

/* A copy of the car lanes with nodes in all their cells. Cars start on nodes only, so a few long links hold few cars. */
Network network_with_all_nodes(const Map* map, const Network* lanes);

void network_move(const Map* map, Network* network, int node, int cell);

#endif
