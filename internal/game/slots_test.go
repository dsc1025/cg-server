package game

import "testing"

func TestLayoutAndReuse(t *testing.T) {
	c := Capacity{Connections: 1, Dummies: 1, Pets: 1, NPCs: 1, Objects: 1, Items: 1, Battles: 1, Dungeons: 1, MapJobs: 1}
	layout, err := c.Layout()
	if err != nil || layout.Pets.Base != 2 || layout.NPCs.Base != 3 {
		t.Fatalf("layout: %+v %v", layout, err)
	}
	for _, r := range []Range{layout.Connections, layout.Players, layout.Pets, layout.NPCs,
		layout.Objects, layout.Items, layout.Battles, layout.Dungeons, layout.MapJobs} {
		s, err := NewSlots[int](r.Base, r.Count)
		if err != nil {
			t.Fatal(err)
		}
		first, ok := s.Acquire(10)
		if !ok || first.Number() != r.Base {
			t.Fatal("wrong first slot")
		}
		for i := 1; i < r.Count; i++ {
			if _, ok := s.Acquire(i); !ok {
				t.Fatal("early exhaustion")
			}
		}
		if _, ok := s.Acquire(0); ok || !s.Release(first) || s.Release(first) {
			t.Fatal("invalid capacity or double release")
		}
		next, ok := s.Acquire(20)
		if !ok || next.Number() != first.Number() || next == first {
			t.Fatal("bad reuse")
		}
		if value, ok := s.Lookup(first); ok || value != nil || s.Release(first) {
			t.Fatal("stale handle")
		}
		if value, ok := s.Lookup(next); !ok || *value != 20 {
			t.Fatal("lost new owner")
		}
	}
	c.NPCs = -1
	if invalid, err := c.Layout(); err == nil || invalid != (Layout{}) {
		t.Fatal("partially published invalid layout")
	}
}
