package app

import (
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestPartyCandidates(t *testing.T) {
	s := walkServer(t)
	p, q, b := s.links[0], s.links[1], s.links[2]
	v, l, m := s.observer(p), s.observer(q), s.observer(b)
	v.login.State.Dir = 2
	move := func(link *link, who *player, x int32) {
		link.recipient.X, who.login.State.X = x, x
		s.world.Objects.Move(who.presence.Object, cell(link))
	}
	move(q, l, 41)
	if !s.partyCandidates(p, v) || len(v.walk.candidates) != 0 {
		t.Fatal("closed")
	}
	l.login.State.DataFlags1 = 8
	move(b, m, 41)
	m.login.State.DataFlags1 = 8
	if !s.partyCandidates(p, v) || len(v.walk.candidates) != 2 {
		t.Fatal("multiple")
	}
	if got, _ := s.selectParty(p, v, 1); got == nil {
		t.Fatal("choice")
	}
	if got, _ := s.selectParty(p, v, 1); got != nil {
		t.Fatal("replay")
	}
	l.walk.members[0] = b.entry.ID
	m.walk.follower = true
	move(q, l, 44)
	if !s.partyCandidates(p, v) || len(v.walk.candidates) != 1 {
		t.Fatal("via member")
	}
	if got, _ := s.selectParty(p, v, 1); got != nil {
		t.Fatal("distant leader")
	}
	s.partyCandidates(p, v)
	move(q, l, 40)
	if got, _ := s.selectParty(p, v, 1); got != q {
		t.Fatal("leader")
	}
	s.partyCandidates(p, v)
	l.walk.members = [4]session.ID{b.entry.ID, s.links[3].entry.ID, s.links[4].entry.ID, s.links[5].entry.ID}
	if got, _ := s.selectParty(p, v, 1); got != nil {
		t.Fatal("full")
	}
	l.walk.members[3] = session.ID{}
	s.partyCandidates(p, v)
	b.entry.Closing = true
	if got, _ := s.selectParty(p, v, 1); got != nil {
		t.Fatal("disconnected")
	}
}
