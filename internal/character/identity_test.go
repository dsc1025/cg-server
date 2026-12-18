package character

import (
	"testing"
	"time"
)

func TestIdentity(t *testing.T) {
	var mt twister
	mt.seed(5489)
	if mt.next() != 3499211612 || mt.next() != 581869302 || base62(-62) != "-10" {
		t.Fatal("unexpected random stream or encoding")
	}
	g := NewGenerator(5488)
	start := time.UnixMilli(0x18b323925eb + 100000000000)
	seen := make(map[Identity]bool)
	for range 4096 {
		id, ok := g.Next(start)
		if !ok || seen[id] {
			t.Fatalf("invalid or duplicate identity %q", id)
		}
		seen[id] = true
	}
	for _, now := range []time.Time{start, start.Add(-time.Second)} {
		if _, ok := g.Next(now); ok {
			t.Fatal("expected retry")
		}
	}
	if id, ok := g.Next(start.Add(time.Millisecond)); !ok || seen[id] {
		t.Fatal("did not recover")
	}
}
