package resource

import "testing"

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
