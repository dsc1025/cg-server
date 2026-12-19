package game

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestMineMasterMarker(t *testing.T) {
	for _, invalid := range []bool{false, true} {
		dest := "1,1,2,1"
		if invalid {
			dest = "1,1,99,1"
		}
		f := [22]int32{5: 1, 6: 1, 20: 1}
		w := npcWorld(t, 2, 3, 2, resource.NPC{Type: 13, Fields: f, Argument: "1,1,0,0|0,1,1,1|" + dest + "|2"}, resource.NPC{Fields: f, Argument: "0|1|1|1"})
		d := w.Objects.data
		d.Dungeons = resource.NewActiveDungeons(1)
		floor := &resource.Map{Width: 3, Height: 2, DungeonID: 3, Sequence: 1}
		d.Maps[resource.Location{Group: 1, Floor: 1}] = floor
		if !d.Dungeons.Publish(resource.DungeonKey{Config: 3, Sequence: 1}, resource.DungeonRows{}) {
			t.Fatal("publish")
		}
		if w.SpawnNPCs(time.Unix(100, 0), false, NPCFactory{Messages: map[int32]string{846: "%s的%s", 850: "矿"}}) != 2 {
			t.Fatal("spawn")
		}
		from := Cell{1, 1, 0, 0}
		objects := w.Objects.At(from)
		master, warp := w.NPC(objects[0]), w.NPC(objects[1])
		var changes []NPCChange
		notify := func(c NPCChange) { changes = append(changes, c) }
		w.TickNPCs(110, notify)
		marker := &character.Item{}
		marker.Fields[0], marker.Text[2] = 19111, "甲"
		h, ok := w.PlaceBox(Cell{0, 1, 1, 1}, marker, 111)
		if !ok {
			t.Fatal("marker")
		}
		w.TickNPCs(119, notify)
		if len(changes) != 0 || master.Mine.Owner != "" {
			t.Fatal("early")
		}
		w.TickNPCs(120, notify)
		marker.Text[2] = "乙"
		w.TickNPCs(131, notify)
		if floor.Name != "甲的矿" || master.Mine.Owner != "甲" || master.Mine.polling || w.Objects.Appearance(h).Item != marker {
			t.Fatal(floor.Name, master.Mine)
		}
		x, y, count := int32(2), int32(1), 6
		if invalid {
			x, y, count = 0, 0, 4
		}
		if len(changes) != count || warp.State.X != x || warp.State.Y != y || master.State.X != max(0, x-1) || master.State.Y != 0 {
			t.Fatal(changes, warp.State.X, master.State.X)
		}
		for _, n := range []*NPC{master, warp} {
			obj, ok := w.Objects.Get(n.Object)
			if !ok || obj.Cell() != (Cell{1, 1, n.State.X, n.State.Y}) {
				t.Fatal("position")
			}
		}
	}
}
