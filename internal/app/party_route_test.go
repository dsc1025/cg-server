package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
	"testing"
	"time"
)

func TestFullPartyTransfer(t *testing.T) {
	s := walkServer(t)
	s.cfg.messages = map[int32]string{498: "join %s", 503: "leave %s"}
	p := s.links[0]
	l := s.observer(p)
	l.login.State.DataFlags1 = 8
	var before [5]game.Cell
	for i := range before {
		q := s.links[i]
		before[i] = cell(q)
		if i > 0 {
			if _, ok := s.joinParty(q, s.observer(q), p, l); !ok {
				t.Fatal(i)
			}
		}
	}
	if _, ok := s.joinParty(s.links[5], s.observer(s.links[5]), p, l); ok {
		t.Fatal("overflow")
	}
	dest := game.Cell{Floor: 2, X: 45, Y: 34}
	last := s.observer(s.links[4])
	last.displaySlot = 0
	if s.warpParty(p, point(dest), time.Now()) {
		t.Fatal("invalid pet")
	}
	for i, c := range before {
		q := s.links[i]
		v := s.observer(q)
		if v == nil || cell(q) != c || v.walk.sequence != 256 || v.walk.follower != (i != 0) || len(s.partyIDs(q, v)) != 5 {
			t.Fatal("rollback", i)
		}
	}
	last.displaySlot = -1
	if !s.warpParty(p, point(dest), time.Now()) {
		t.Fatal("warp")
	}
	for i := range before {
		q := s.links[i]
		v := s.observer(q)
		if v == nil || cell(q) != dest || v.walk.sequence != 257 || len(s.partyIDs(q, v)) != 5 {
			t.Fatal("transfer", i)
		}
	}
	s.links[4].entry.Closing = true
	s.walkParty(p, l, 2)
	if last.walk.follower || len(s.partyIDs(p, l)) != 4 {
		t.Fatal("drop")
	}
}

func TestPartyRoute(t *testing.T) {
	s := walkServer(t)
	s.cfg.messages = map[int32]string{498: "join %s", 499: "joined", 501: "which\n", 502: "disband", 503: "left %s", 504: "left"}
	s.route.handlers = map[string]handler{"party": s.receiveParty, "party_window": s.receiveParty}
	p, q, b := s.links[0], s.links[1], s.links[2]
	v, l, m := s.observer(p), s.observer(q), s.observer(b)
	move := func(p *link, v *player, x int32) {
		v.login.State.X, p.recipient.X = x, x
		v.login.State.Dir = 2
		v.login.State.DataFlags1 = 8
		if !s.world.Objects.Move(v.presence.Object, cell(p)) {
			t.Fatal("move")
		}
	}
	move(p, v, 40)
	move(q, l, 41)
	move(b, m, 41)
	route := func(p *link, line string) string {
		t.Helper()
		status, out := s.route.route(p.entry, p.owner, []byte(line), time.Unix(10, 0))
		if status != handled {
			t.Fatal(line, status)
		}
		return string(out)
	}
	zn := func(p *link, n int32) string { return route(p, Numbers("zn", cell(p).X, cell(p).Y, n)) }
	if got := zn(p, 1); !strings.HasPrefix(got, "BZ ") || !p.entry.HasWindow(-1, 4) {
		t.Fatal(got)
	}
	idx := int32(1)
	if v.walk.candidates[0].id != q.entry.ID {
		idx = 2
	}
	pick := Numbers("xD", 40, 30, 4, -1, 0, idx)
	if got := route(p, pick); !strings.Contains(got, partyMember(0, l)+partyMember(1, v)) || !strings.Contains(got, "TNT ") || !strings.HasSuffix(got, Numbers("bNY", 1, 1)) || route(p, pick) != "" {
		t.Fatal(got)
	}
	move(b, m, 39)
	if got := zn(b, 1); !strings.HasSuffix(got, Numbers("bNY", 1, 1)) || !m.walk.follower || l.walk.members[1] != b.entry.ID {
		t.Fatal(got)
	}
	s.walkParty(q, l, 2)
	if cell(q).X != 42 || cell(p).X != 41 || cell(b).X != 40 {
		t.Fatal("follow", cell(q), cell(p), cell(b))
	}
	if got := zn(p, 0); !strings.HasSuffix(got, partyMember(1, nil)+Numbers("bNY", 0, 1)) || v.walk.follower || cell(b).X != 41 || !m.walk.follower {
		t.Fatal(got, cell(b))
	}
	if got := zn(q, 0); !strings.HasPrefix(got, Numbers("bNY", 0, 1)) || m.walk.follower || l.walk.members != [4]session.ID{} {
		t.Fatal(got)
	}
	move(b, m, 39)
	move(p, v, 40)
	if got := zn(b, 1); !m.walk.follower || v.walk.members[0] != b.entry.ID {
		t.Fatal(got)
	}
	p.entry.Closing = true
	s.removePlayer(p.entry.ID, v)
	if m.walk.follower {
		t.Fatal("leader disconnected")
	}
}
