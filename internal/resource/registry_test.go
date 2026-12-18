package resource

import "testing"

func TestMapGroups(t *testing.T) {
	a, b := &Map{Width: 2, Height: 2}, &Map{Width: 2, Height: 2, Extension: []byte{1}}
	d := Data{Dungeons: newActive(1), Maps: Maps{{0, 3}: a, {4, 3}: b}}
	d.Dungeons.load("1\t1\t0\t3\t0\t0\t1\t1\t0\t1\t2\t0\t0\t0\n2\t1\t4\t3\t0\t0\t1\t1\t0\t1\t2\t0\t0\t0", false)
	if d.bindEncounters() != nil || a.Encounters[3] != 0 || b.Encounters[0] != 1 || b.Encounters[3] != 65535 || d.FindMap(Location{2, 3}) != nil {
		t.Fatal("group or boundary")
	}
	loc := Location{1, 3}
	k := DungeonKey{3, 1}
	d.Maps[loc] = &Map{DungeonID: 3, Sequence: 1}
	if d.FindMap(loc) != nil || !d.Dungeons.Publish(k, DungeonRows{}) || d.FindMap(loc) == nil || !d.Dungeons.Release(k) || d.FindMap(loc) != nil {
		t.Fatal("instance")
	}
}
