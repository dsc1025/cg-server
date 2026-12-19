package game

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/resource"
)

func TestDungeonEntitiesRollbackAndRelease(t *testing.T) {
	k := resource.DungeonKey{Config: 7, Sequence: 8}
	for _, limit := range []int{5, 6} {
		defs := []resource.NPC{}
		for _, kind := range []int{0, 8, 9, 10, 11, 13} {
			n := resource.NPC{Type: kind, Fields: [22]int32{1, 7, 8, 1, 1, 1, 1, 20: 1}}
			if kind == 0 {
				n.Fields[5], n.Fields[18], n.Argument = 0, 1234, "1|1|0|0|15|"
			}
			defs = append(defs, n)
		}
		w := npcWorld(t, limit, 8, 1, defs...)
		d := w.Objects.data
		d.Dungeons = resource.NewActiveDungeons(1)
		d.Maps[resource.Location{Group: 1, Floor: 1}] = &resource.Map{DungeonID: 7, Sequence: 8, Width: 3, Height: 2}
		outside := d.Maps[resource.Location{Floor: 1}]
		outside.Objects = []uint16{99, 0, 0, 0, 0, 0}
		keys := []resource.DungeonKey{k}
		if w.SpawnDungeonNPCs(keys, 100, nil) {
			t.Fatal("inactive")
		}
		d.Dungeons.Publish(k, resource.DungeonRows{})
		var changes []NPCChange
		notify := func(c NPCChange) { changes = append(changes, c) }
		ok := w.SpawnDungeonNPCs(keys, 100, notify)
		if ok != (limit == 6) {
			t.Fatal(limit, ok)
		}
		if ok {
			if len(changes) != 6 || outside.Objects[0] != 1234 || w.Usage().NPCs.Used != 6 || w.SpawnDungeonNPCs(keys, 100, nil) {
				t.Fatal(changes)
			}
			if !w.ReleaseDungeonNPCs(k, notify) || len(changes) != 12 {
				t.Fatal("release", changes)
			}
		} else if len(changes) != 0 {
			t.Fatal("partial broadcast")
		}
		if w.Usage().NPCs.Used != 0 || w.Usage().Objects.Used != 0 || outside.Objects[0] != 99 || w.SpawnNPCs(time.Unix(101, 0), false, NPCFactory{}) != 0 {
			t.Fatal(w.Usage(), outside.Objects)
		}
	}
}
