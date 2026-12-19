package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func npcWorld(t *testing.T, actors, objects, items int, defs ...resource.NPC) *World {
	t.Helper()
	d := worldData()
	d.NPCs = defs
	w, err := NewWorld(d, Capacity{Connections: 3, Dummies: 1, Pets: 2, NPCs: actors, Objects: objects, Items: items, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	return w
}

func TestNPCBatchCursor(t *testing.T) {
	d := resource.NPC{Type: 8, Fields: [22]int32{6: 1, 20: 2}}
	defs := make([]resource.NPC, 501)
	for i := range defs {
		defs[i] = d
	}
	w := npcWorld(t, 1, 2, 1, defs...)
	at := time.Unix(1, 0)
	if w.SpawnNPCs(at, true, NPCFactory{}) != 1 || w.npcCursor < 1 || w.npcCursor > 500 || w.npcSpawns[500].last != 0 {
		t.Fatal(w.npcCursor)
	}
	first := w.npcCursor
	w.SpawnNPCs(at.Add(time.Second), true, NPCFactory{})
	if w.npcSpawns[first].last != 2000000 {
		t.Fatal("cursor did not advance")
	}
	n := w.npcs.entries[0].value
	n.State.X++
	w.npcCursor = 0
	if w.SpawnNPCs(at.Add(2*time.Second), true, NPCFactory{}) != -1 {
		t.Fatal("invalid map binding")
	}
}

func TestNPCRegistration(t *testing.T) {
	at := time.Unix(5, 0)
	d := resource.NPC{Type: 8, Name: strings.Repeat("门", 11), Fields: [22]int32{6: 1, 17: 10, 18: 1234, 19: 1, 20: 1}}
	bad := d
	bad.Fields[7], bad.Fields[9] = 3, 3
	for _, limits := range [][2]int{{1, 2}, {2, 1}} {
		w := npcWorld(t, limits[0], limits[1], 1, bad, d, d)
		if w.SpawnNPCs(at, false, NPCFactory{}) != 1 || w.Usage().NPCs.Used != 1 || w.Usage().Objects.Used != 1 {
			t.Fatal(w.Usage())
		}
		h := w.Objects.At(Cell{Floor: 1})[0]
		n := w.NPC(h)
		o, _ := w.Objects.Get(h)
		if n == nil || n.index != 1 || n.State.Dir != 2 || len(n.State.Name) != 30 || o.Fields[1] != 6 || h.Number() != 1%limits[1] {
			t.Fatal(n, o, h.Number())
		}
		if !w.ReleaseNPC(h) || w.ReleaseNPC(h) || w.NPC(h) != nil || w.Usage().NPCs.Used != 0 || w.Usage().Objects.Used != 0 {
			t.Fatal("release")
		}
		if w.SpawnNPCs(at.Add(time.Millisecond), false, NPCFactory{}) != 0 ||
			w.SpawnNPCs(at.Add(time.Millisecond+time.Microsecond), false, NPCFactory{}) != 1 || w.NPC(h) != nil {
			t.Fatal("delay or stale handle")
		}
	}
}

func TestNPCShopRollback(t *testing.T) {
	d := resource.NPC{Type: 15, Argument: strings.Repeat("|", 57) + "1|1|-1", Fields: [22]int32{6: 1, 20: 1}}
	f := NPCFactory{Roll: func(lo, hi int) int { return lo }}
	for _, size := range []int{2, 3} {
		w := npcWorld(t, 1, 1, size, d)
		w.Objects.data.Items = &resource.Items{Templates: []resource.Template{{Fields: [79]int32{1}}}, Index: map[int32]int{1: 0}}
		got := w.SpawnNPCs(time.Unix(1, 0), false, f)
		if got != size-2 || w.Usage().Items.Used != got*2 {
			t.Fatal(got, w.Usage())
		}
		if got == 1 {
			h, _ := w.Objects.ByNumber(0)
			n := w.NPC(h)
			for _, item := range n.Stock {
				v, ok := w.items.Lookup(item)
				if !ok || v.Item.Fields[9] != 1 || v.Item.Fields[63] != 1 {
					t.Fatal("stock")
				}
			}
			w.ReleaseNPC(h)
		}
		if u := w.Usage(); u.NPCs.Used != 0 || u.Items.Used != 0 || u.Objects.Used != 0 {
			t.Fatal(u)
		}
	}
}
