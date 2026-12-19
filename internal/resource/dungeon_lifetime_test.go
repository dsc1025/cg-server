package resource

import "testing"

func TestDungeonQueueCursors(t *testing.T) {
	q := NewDungeonQueue(3)
	if q.Claim(0) != nil || !q.Enqueue(8) || !q.Enqueue(8) || !q.Enqueue(9) || q.Enqueue(10) {
		t.Fatal("capacity")
	}
	a, b := q.Claim(0), q.Claim(1)
	if a.Config != 8 || b.Config != 9 || q.Claim(0) != nil || !q.Complete(b) || q.Claim(1) != nil {
		t.Fatal("concurrent claims")
	}
	if !q.Complete(a) || !q.Enqueue(7) {
		t.Fatal("requeue")
	}
	c, d := q.Claim(0), q.Claim(1)
	if c.Config != 8 || d.Config != 7 || q.Complete(a) || !q.Complete(c) || !q.Complete(d) {
		t.Fatal("stale completion or cursor")
	}
}

func TestDungeonExpiryBoundaries(t *testing.T) {
	a := NewActiveDungeons(3)
	k := DungeonKey{8, 2}
	c := new(DungeonConfig)
	c.Fields[4] = 200
	if !a.Register(k, DungeonRows{}, c, Point{}, "test", 100, false) {
		t.Fatal("register")
	}
	counter := int32(1)
	if a.NextSequence(&counter) || counter != 1 {
		t.Fatal("sequence collision")
	}
	count := 0
	warn := func(e DungeonLifetime) { count++ }
	if len(a.DueEntries(120, warn)) != 0 || count != 0 || len(a.DueEntries(121, warn)) != 0 || count != 1 || len(a.DueEntries(300, warn)) != 0 || count != 1 {
		t.Fatal("warning boundary", count)
	}
	due := a.DueEntries(301, warn)
	if len(due) != 1 || count != 1 || !a.Release(k) {
		t.Fatal("deadline")
	}
	d := &Data{Dungeons: a}
	c.Fields[4] = 0
	if !a.Register(k, DungeonRows{}, c, Point{}, "", 100, false) || d.ReleaseDungeon(due[0], nil) || len(a.DueEntries(400, nil)) != 0 {
		t.Fatal("stale lifetime")
	}
	if !a.FinishMine(2) || len(a.DueEntries(400, nil)) != 1 || !a.Release(k) {
		t.Fatal("mine")
	}
	if !a.Register(k, DungeonRows{}, c, Point{}, "", 100, true) || len(a.DueEntries(101, nil)) != 0 || len(a.DueEntries(102, nil)) != 1 {
		t.Fatal("failed generation")
	}
}
