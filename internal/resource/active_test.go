package resource

import "testing"

func TestDungeonEntranceLifetime(t *testing.T) {
	a := newActive(2)
	k := DungeonKey{Config: 7, Sequence: 11}
	from := Point{Location: Location{Floor: 200}, X: 3, Y: 4}
	to := Point{Location: Location{Group: 1, Floor: 9}}
	m := &Map{DungeonID: k.Config, Sequence: k.Sequence}
	d := Data{Dungeons: a, Maps: Maps{to.Location: m}, Warps: map[Point]Point{from: to}}
	if len(d.DungeonEntrances()) != 0 || !a.Publish(k, DungeonRows{}) {
		t.Fatal("inactive entrance")
	}
	got := d.DungeonEntrances()
	if len(got) != 1 || got[0].Point != from || got[0].DungeonKey != k || got[0].Index != 0 {
		t.Fatal(got)
	}
	if !a.Release(k) || len(d.DungeonEntrances()) != 0 {
		t.Fatal("expired entrance")
	}
	k.Sequence++
	if !a.Publish(k, DungeonRows{}) || len(d.DungeonEntrances()) != 0 {
		t.Fatal("old map reused")
	}
	m.Sequence = k.Sequence
	if got := d.DungeonEntrances(); len(got) != 1 || got[0].DungeonKey != k {
		t.Fatal(got)
	}
}

func TestActive(t *testing.T) {
	a := newActive(1)
	k := DungeonKey{9, 3}
	npc := "type\tname\t1\t9\t3"
	enc := "9\t3\t1"
	a.load(npc+"\ntype\tname\t0\t9\t3", true)
	a.load(enc+"\n9\t3\t0", false)
	if a.Contains(k) || len(a.Rows(1, k).NPC) != 0 || len(a.Rows(0, k).Encounters) != 1 {
		t.Fatal("restored old instance")
	}
	r := DungeonRows{[]string{npc}, []string{enc}}
	if a.Publish(DungeonKey{9, 4}, r) || !a.Publish(k, r) || a.Publish(k, r) || a.Publish(DungeonKey{}, DungeonRows{}) {
		t.Fatal("publication")
	}
	r.NPC[0] = "bad"
	a.Rows(1, k).Encounters[0] = "bad"
	if a.Rows(1, k).NPC[0] != npc || a.Rows(1, k).Encounters[0] != enc || !a.Release(k) || a.Contains(k) || len(a.Rows(1, k).Encounters) != 0 || len(a.Rows(0, k).NPC) != 1 {
		t.Fatal("isolation")
	}
}
