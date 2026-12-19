package app

import (
	"testing"
	"time"
)

func TestGMFollowChar(t *testing.T) {
	s, v, send := gmFixture(t)
	s.cfg.messages[1850], s.cfg.messages[1857] = "follow %s", "stop %s"
	q := s.links[1]
	leader := s.observer(q)
	v.login.State.Dir = 2
	if send("[followchar a]") != textPacket("Zd", "GM command failed: cannot follow self.") || send("[followchar |b]") != textPacket("Zd", "GM command failed: named player not in front.") {
		t.Fatal("target")
	}
	send("[warpuser b 0 1 41 30]")
	if got := send("[followchar |b|]"); got != textPacket("Zd", "follow b") || leader.companion.id != s.links[0].entry.ID {
		t.Fatal(got)
	}
	r := s.links[2]
	other := &gmCall{s: s, p: r, v: s.observer(r), args: "b"}
	if got := other.followChar(); got != textPacket("Zd", "GM command failed: target already followed.") {
		t.Fatal(got)
	}
	to := point(cell(q))
	to.X++
	if !s.warpParty(q, to, time.Unix(101, 0)) || point(cell(s.links[0])) != to {
		t.Fatal("warp")
	}
	if got := send("[followchar]"); got != textPacket("Zd", "stop b") || leader.companion != (partyCandidate{}) {
		t.Fatal(got)
	}
	if got := send("[followchar b]"); got != textPacket("Zd", "follow b") {
		t.Fatal(got)
	}
	s.clearFollow(q.entry.ID, leader)
	if v.following != (partyCandidate{}) || leader.companion != (partyCandidate{}) {
		t.Fatal("logout")
	}
}

func TestGMCompanionWatch(t *testing.T) {
	s, _ := battleMenuFixture(t)
	h := pollDuel(t, s, 1)
	p := s.links[0]
	v, leader := s.observer(p), s.observer(s.links[1])
	leader.companion = partyCandidate{id: p.entry.ID, object: v.presence.Object}
	if !s.watchCompanion(leader, h, time.Unix(202, 0)) {
		t.Fatal("watch")
	}
	if b, ok := s.world.Battle(v.battle); !ok || b.Observed != h {
		t.Fatal("wrong battle")
	}
}
