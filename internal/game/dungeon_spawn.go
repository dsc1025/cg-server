package game

import (
	"slices"

	"github.com/dsc1025/cg-server/internal/resource"
)

// SpawnDungeonNPCs runs synchronously after map publication. No client sees a
// partial batch if one of the required objects cannot be allocated.
func (w *World) SpawnDungeonNPCs(keys []resource.DungeonKey, now int32, notify func(NPCChange)) bool {
	d := w.Objects.data
	if d.Dungeons == nil || len(keys) == 0 {
		return false
	}
	for _, k := range keys {
		if !d.Dungeons.Contains(k) {
			return false
		}
	}
	for len(w.npcSpawns) < len(d.NPCs) {
		w.npcSpawns = append(w.npcSpawns, npcSpawn{})
	}
	targets := map[int]bool{}
	for i := d.BaseNPCCount; i < len(d.NPCs); i++ {
		n := &d.NPCs[i]
		f := &n.Fields
		k := resource.DungeonKey{Config: f[1], Sequence: f[2]}
		if f[0] != 1 || !slices.Contains(keys, k) {
			continue
		}
		loc := n.Position().Location
		if loc.Group != 1 && n.Type == 0 {
			var args [2]int32
			n.Arguments(args[:])
			loc = resource.Location{Group: int(args[0]), Floor: uint32(args[1])}
		}
		if !d.DungeonMatches(loc, k) || w.npcSpawns[i].count != 0 {
			return false
		}
		targets[i] = true
	}
	for i := d.BaseNPCCount; i < len(d.NPCs); i++ {
		if !targets[i] {
			continue
		}
		kind := d.NPCs[i].FixedKind()
		if kind == 0 || !w.spawnNPC(i, kind, uint32(now), NPCFactory{Messages: d.Messages}) {
			for _, k := range keys {
				w.ReleaseDungeonNPCs(k, nil)
			}
			return false
		}
	}
	if notify != nil {
		for _, slot := range w.npcs.entries {
			if n := slot.value; n != nil && targets[n.index] {
				obj, _ := w.Objects.Get(n.Object)
				notify(NPCChange{Object: n.Object, Cell: obj.Cell(), Show: true, Region: n.dungeonMarker != nil})
			}
		}
	}
	return true
}
