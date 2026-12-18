package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestWarpParty(t *testing.T) {
	s := walkServer(t)
	p, q := s.links[0], s.links[3]
	v, w := s.observer(p), s.observer(q)
	old := cell(p)
	dest := game.Cell{Floor: 2, X: 45, Y: 34}
	for i := 0; i < 5; i++ {
		if _, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{2, 1, 0, 1, 1, 1}}); !ok {
			t.Fatal("fill")
		}
	}
	v.walk.members[0] = q.entry.ID
	w.walk.follower = true
	w.walk.commands = "aaa"
	if s.warpParty(p, resource.Point{X: -1}, time.Now()) {
		t.Fatal("invalid")
	}
	w.login.State.WhichType = 0
	if s.warpParty(p, point(dest), time.Now()) || cell(p) != old {
		t.Fatal("invalid follower")
	}
	w.login.State.WhichType = 1
	w.displaySlot = 0
	if s.warpParty(p, point(dest), time.Now()) || cell(p) != old || s.observer(p) != v || len(s.world.Objects.At(dest)) != 0 {
		t.Fatal("rollback")
	}
	w.displaySlot = -1
	s.cfg.data.Warps = map[resource.Point]resource.Point{point(old): point(dest)}
	_, out := s.receiveWarp(request{entry: p.entry, fields: []string{"pg", protocol.Number(10), "1", protocol.Number(40), protocol.Number(30), "8"}})
	if string(out) != Numbers("EZ", 1, 1) || cell(p) != dest || cell(q) != dest || s.observer(p) != v || s.observer(q) != w || w.walk.commands != "" || w.walk.sequence != 257 || len(s.world.Objects.At(old)) != 0 || len(s.world.Objects.At(dest)) != 2 {
		t.Fatal(string(out), cell(p), cell(q))
	}
}
