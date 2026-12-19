package app

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
)

func guildFixture(t *testing.T) (*server, *storage.Guild, *guildProbe, func(int, string) string) {
	t.Helper()
	s := walkServer(t)
	db := new(guildProbe)
	setGuildProbe(s, db)
	s.cfg.messages[1435] = "%s invites to %s"
	s.cfg.messages[1436] = "invited %s"
	s.saves.queue = testOrdered(t, 10)
	p := s.links[0]
	leader := s.observer(p)
	leader.login.State.Dir = 2
	leader.login.State.GuildID, leader.login.State.TitleID, leader.login.State.Sequence = 10001, 0, 1
	g := &storage.Guild{ID: 10001, GuildRequest: storage.GuildRequest{Leader: p.owner, Server: 1, Name: "family", Room: "hall", Sequence: 1}, Members: []storage.GuildMember{{Key: p.owner, Title: 0, Sequence: 1, Online: 1, Name: "a"}}}
	g.Titles[0], g.Permissions[0] = "leader", 31
	g.Titles[31], g.Permissions[31] = "member", 64
	s.guilds[g.ID] = g
	s.guildDisplay(leader)
	for i := 1; i <= 2; i++ {
		peer := s.links[i]
		v := s.observer(peer)
		clearMembership(&v.login.State)
		v.trial = 7
		v.login.State.DataFlags1 = 0x400
		v.login.State.X, peer.recipient.X = int32(40+i), int32(40+i)
		s.world.Objects.Move(v.presence.Object, cell(peer))
	}
	r := gameplayRouter(s)
	return s, g, db, func(i int, line string) string {
		p := s.links[i]
		result, data := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
		if result != handled {
			t.Fatal("route", line, result)
		}
		return string(data)
	}
}

func TestGuildInviteAndRoles(t *testing.T) {
	s, g, db, send := guildFixture(t)
	q := s.saves.queue
	wait := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
	leader, target := s.observer(s.links[0]), s.observer(s.links[1])
	leader.bundle.SetContact(leader.lock.Key, 0, makeContact(target, 9))
	invite := Numbers("npzi", 40, 30)
	accept := Numbers("xD", 41, 30, 389, -1, 1)
	if !strings.Contains(send(0, invite), "invited") || send(0, invite) != "" {
		t.Fatal("duplicate invitation")
	}
	send(1, accept)
	send(1, accept)
	if len(g.Members) != 1 || len(q.pending) != 1 {
		t.Fatal("early commit")
	}
	wait()
	if len(db.changes) != 1 || len(g.Members) != 2 || target.guildTitle != "member" || target.login.State.Sequence != 2 || leader.bundle.AddressBook()[0].Guild != g.ID {
		t.Fatal("join", g.Members, target.guildTitle, leader.bundle.AddressBook()[0])
	}
	if out := send(1, Numbers("CZ", 99)); !strings.Contains(out, "yuD ") || !strings.Contains(out, "aDn ") || send(1, Numbers("CZ", 100)) != "" {
		t.Fatal("roster", out)
	}
	title := strings.TrimSuffix(Numbers("GY", 4, 3), "\n") + protocol.Escape("officer") + " \n"
	send(1, title)
	send(1, Numbers("dbQC", 1))
	send(0, Numbers("uHb", 1, 31))
	send(0, Numbers("XIsR", g.ID))
	if len(q.pending) != 0 {
		t.Fatal("unauthorized")
	}
	send(0, title)
	wait()
	send(0, Numbers("uHb", 2, 4))
	wait()
	if target.guildTitle != "officer" || g.Permissions[4] != 67 || leader.bundle.AddressBook()[0].Title != 4 {
		t.Fatal("title")
	}
	send(0, strings.TrimSuffix(Numbers("Ufm", 2), "\n")+"newname \n")
	wait()
	if target.guildName != "newname" {
		t.Fatal("rename")
	}
	target.login.State.TitleID, target.login.State.Sequence = 31, 99
	if _, m := s.membership(target); m != nil {
		t.Fatal("stale member")
	}
	s.restoreMembership(&target.login.State, target.lock.Key)
	if target.login.State.TitleID != 4 || target.login.State.Sequence != 2 {
		t.Fatal("relogin")
	}
	for i := int32(3); i <= 6; i++ {
		g.Members = append(g.Members, storage.GuildMember{Key: character.Key{Account: "offline", Registration: i}, Sequence: i, Title: 31})
	}
	send(1, Numbers("XIsR", g.ID))
	wait()
	if target.login.State.GuildID != -1 || target.guildName != "" || len(g.Members) != 5 {
		t.Fatal("leave")
	}
	send(0, invite)
	send(1, accept)
	wait()
	send(0, Numbers("dbQC", 2))
	if len(q.pending) != 0 || target.login.State.Sequence != 7 {
		t.Fatal("stale removal")
	}
	db.failure = storage.ErrConflict
	send(0, Numbers("dbQC", 7))
	wait()
	if target.login.State.GuildID != g.ID {
		t.Fatal("failed removal")
	}
	db.failure = nil
	send(0, Numbers("dbQC", 7))
	wait()
	if target.login.State.GuildID != -1 || leader.bundle.AddressBook()[0].Guild != -1 {
		t.Fatal("remove")
	}
}

func TestGuildInvitationWindows(t *testing.T) {
	s, g, _, send := guildFixture(t)
	p := s.links[2]
	v := s.observer(p)
	p.recipient.X, v.login.State.X = 41, 41
	s.world.Objects.Move(v.presence.Object, cell(p))
	if out := send(0, Numbers("npzi", 40, 30)); !strings.Contains(out, "BZ ") || !s.links[0].entry.HasWindow(-1, 388) {
		t.Fatal(out)
	}
	send(0, strings.TrimSuffix(Numbers("xD", 40, 30, 388, -1, 0), "\n")+"1 \n")
	for _, i := range []int{1, 2} {
		peer := s.links[i]
		if !peer.entry.HasWindow(-1, 389) {
			continue
		}
		g.Permissions[0] = 0
		send(i, Numbers("xD", 41, 30, 389, -1, 1))
		if len(s.saves.queue.pending) != 0 || len(g.Members) != 1 {
			t.Fatal("lost permission")
		}
		return
	}
	t.Fatal("no invitation")
}
func TestGuildOfflineAndRoster(t *testing.T) {
	s, g, db, send := guildFixture(t)
	v := s.observer(s.links[0])
	key := character.Key{Account: "offline", Registration: 2}
	m := storage.GuildMember{Key: key, Name: "off", Sequence: 8, Title: 31, Level: 4, Image: 77}
	g.Members = append(g.Members, m)
	g.Permissions[2], g.Titles[2] = 66, "staff"
	g.Updated = 10
	s.guildPresence(v, true, time.Unix(101, 0))
	data := s.guildPackets(v)
	if !strings.Contains(data, "1|10001|family|hall|0|101|0|1|159|") || !strings.Contains(data, "yuD ") || !strings.Contains(data, "znv 32|0|159|leader|") || !strings.Contains(data, "|8|4|0|77|31") {
		t.Fatal(data)
	}
	s.guildPresence(v, false, time.Unix(102, 0))
	if g.Members[0].Online != 0 || g.Updated != 102 {
		t.Fatal("offline")
	}
	send(0, Numbers("uHb", 8, 2))
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	a := character.State{GuildID: g.ID, TitleID: 31, Sequence: 8}
	s.restoreMembership(&a, key)
	if a.TitleID != 2 || db.changes[0].Member != key {
		t.Fatal("offline title")
	}
	send(0, Numbers("dbQC", 8))
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	s.restoreMembership(&a, key)
	if a.GuildID != -1 || a.TitleID != -1 || a.Sequence != -1 {
		t.Fatal("offline removal")
	}
}
