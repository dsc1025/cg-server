package app

import (
	"strings"
	"testing"
)

func TestGMParty(t *testing.T) {
	s, v, send := gmFixture(t)
	p := s.links[0]
	v.login.State.Dir = 2
	s.cfg.messages[498], s.cfg.messages[503] = "joined %s", "left %s"
	done := textPacket("Zd", "GM command completed.")
	for _, cmd := range []string{"joinparty x", "dischargeparty 1"} {
		if got := send("[" + cmd + "]"); got != textPacket("Zd", "GM command failed: unexpected arguments.") {
			t.Fatal(got)
		}
	}
	if send("[dischargeparty]") != done || send("[joinparty]") != Numbers("bNY", 1, 0)+done {
		t.Fatal("solo")
	}
	move := func(i int) *player {
		q := s.links[i]
		m := s.observer(q)
		m.login.State.X, q.recipient.X = 41, 41
		m.login.State.DataFlags1 = 8
		if !s.world.Objects.Move(m.presence.Object, cell(q)) {
			t.Fatal("move")
		}
		return m
	}
	leader := move(1)
	if got := send("[joinparty]"); !strings.HasSuffix(got, Numbers("bNY", 1, 1)+done) || !v.walk.follower || leader.walk.members[0] != p.entry.ID {
		t.Fatal(got)
	}
	if got := send("[dischargeparty]"); !strings.HasSuffix(got, Numbers("bNY", 0, 1)+done) || v.walk.follower || guildParty(leader) {
		t.Fatal(got)
	}
	move(2)
	if got := send("[joinparty]"); !strings.HasPrefix(got, "BZ ") || !strings.HasSuffix(got, done) || !p.entry.HasWindow(-1, 4) || len(v.walk.candidates) != 2 {
		t.Fatal(got)
	}
	p.entry.CloseWindow()
	v.login.State.DataFlags1 = 8
	if _, ok := s.joinParty(s.links[1], leader, p, v); !ok {
		t.Fatal("create")
	}
	if got := send("[dischargeparty]"); !strings.HasPrefix(got, Numbers("bNY", 0, 1)) || !strings.HasSuffix(got, done) || leader.walk.follower || guildParty(v) {
		t.Fatal(got)
	}
}
