package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
	"time"
)

func walkServer(t *testing.T) *server {
	s, _ := visibilityServer(t)
	m := s.cfg.data.FindMap(resource.Location{Floor: 1})
	m.Extension = []byte{1}
	m.Tiles = make([]uint16, 10000)
	m.Collision = make([]uint16, 10000)
	m.Objects = make([]uint16, 10000)
	for _, p := range s.links {
		if v := s.observer(p); v != nil {
			v.walk = walkState{sequence: 256, speed: 100}
			v.login.State.WalkInterval = 250
		}
	}
	return s
}
func TestWalkQueue(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	now := time.Unix(100, 0)
	walk := func(x int32, cmd string, seq int32) {
		t.Helper()
		if result, _ := s.receiveWalk(request{entry: p.entry, now: now, fields: []string{"zA", protocol.Number(x), protocol.Number(30), cmd, protocol.Number(seq)}}); result != handled {
			t.Fatal(result)
		}
	}
	walk(40, "cc", 255)
	if v.login.State.X != 40 {
		t.Fatal("sequence")
	}
	v.area.Override8A4 = 1
	v.walk.riding = true
	v.walk.extraCost = true
	walk(40, "ccc", 256)
	if v.login.State.X != 41 || v.walk.commands != "cc" || v.walk.riding || v.walk.cost != 2 || v.area.Override8A4 != 0 {
		t.Fatal(v.walk)
	}
	for _, ms := range []int{249, 250} {
		s.tickWalk(game.Tick{Wall: now.Add(time.Duration(ms) * time.Millisecond)})
		if v.login.State.X != 41+int32(ms/250) {
			t.Fatal(ms)
		}
	}
	m := s.cfg.data.FindMap(resource.Location{Floor: 1})
	m.SetWalkable(43, 30, -1)
	s.tickWalk(game.Tick{Wall: now.Add(time.Second)})
	if v.walk.commands != "" || v.login.State.X != 42 || v.login.State.Dir != 2 || s.observer(p) != v {
		t.Fatal("block", v.walk, v.login.State.X, v.login.State.Dir, p.entry.Closing)
	}
	walk(50, "ccc", 256)
	if v.walk.commands != "" || v.login.State.X != 42 {
		t.Fatal("correct")
	}
	walk(41, "A", 256)
	if v.login.State.X != 41 || v.login.State.Dir != 0 {
		t.Fatal("adjacent")
	}
	if s.contains(game.Cell{Floor: 1, X: -1}) {
		t.Fatal("bounds")
	}
}
func TestWalkFollow(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	q := s.links[3]
	m := s.observer(q)
	m.walk.follower = true
	v.walk.members[0] = q.entry.ID
	s.walkParty(p, v, 2)
	if m.login.State.X != 30 {
		t.Fatal(m.login.State.X)
	}
	q.entry.Closing = true
	s.walkParty(p, v, 2)
	if v.walk.members[0] != (session.ID{}) || m.login.State.X != 30 {
		t.Fatal("lost member")
	}
}
