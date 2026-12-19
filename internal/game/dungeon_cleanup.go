package game

import "github.com/dsc1025/cg-server/internal/resource"

func (w *World) DungeonEmpty(k resource.DungeonKey) bool {
	for c, objects := range w.Objects.cells {
		if len(objects) != 0 && w.Objects.data.DungeonMatches(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)}, k) {
			return false
		}
	}
	return true
}

func (w *World) ReleaseDungeonNPCs(k resource.DungeonKey, notify func(NPCChange)) bool {
	d := w.Objects.data
	targets := map[int]bool{}
	for i, n := range d.NPCs {
		if i < d.BaseNPCCount || n.Fields[0] != 1 || n.Fields[2] != k.Sequence {
			continue
		}
		loc := n.Position().Location
		if loc.Group != 1 {
			if n.Type != 0 {
				continue
			}
			var warp [14]int32
			n.Arguments(warp[:])
			if warp[0] != 1 {
				continue
			}
			loc = resource.Location{Group: 1, Floor: uint32(warp[1])}
		}
		m := d.Maps[loc]
		if m == nil || m.Sequence != k.Sequence {
			return false
		}
		if m.DungeonID == k.Config {
			targets[i] = true
		}
	}
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n == nil || !targets[n.index] {
			continue
		}
		obj, ok := w.Objects.Get(n.Object)
		if !ok {
			return false
		}
		change := NPCChange{Object: n.Object, Cell: obj.Cell(), Remove: true, Region: n.dungeonMarker != nil}
		if !w.ReleaseNPC(n.Object) {
			return false
		}
		if notify != nil {
			notify(change)
		}
	}
	for i := range targets {
		d.NPCs[i] = resource.NPC{Type: -1}
		if i < len(w.npcSpawns) {
			w.npcSpawns[i] = npcSpawn{}
		}
	}
	return true
}
