package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
	"time"
)

func TestGMChangeTitle(t *testing.T) {
	s, g, db, _ := guildFixture(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Debugger = 1
	send := func(args string) string {
		out, ok := s.gmCommand(p, v, request{now: time.Unix(321, 0)}, "changetitle "+args)
		if !ok {
			t.Fatal(args)
		}
		return out
	}
	g.Members = append(g.Members, storage.GuildMember{Key: character.Key{Account: "other"}, Sequence: 2, Title: 0}, storage.GuildMember{Key: character.Key{Account: "offline"}, Sequence: 3, Title: 4})
	for _, args := range []string{"offline 0 32", "offline -1 0", "missing 0 1", "offline 0 1 x"} {
		if send(args) == "" {
			t.Fatal(args)
		}
	}
	q := s.saves.queue
	for _, err := range []error{storage.ErrConflict, nil} {
		db.failure = err
		if send("offline 0 0") != "" || v.guildWrite == nil {
			t.Fatal("queue")
		}
		drainUntil(t, q, func() bool { return len(q.pending) == 0 })
		if v.guildWrite != nil || g.Leader != v.lock.Key {
			t.Fatal("leader")
		}
		if err != nil && (v.login.State.TitleID != 0 || g.Members[1].Title != 0 || g.Members[2].Title != 4) {
			t.Fatal("rollback")
		}
	}
	if v.login.State.TitleID != 31 || g.Members[1].Title != 31 || g.Members[2].Title != 0 || len(db.changes[len(db.changes)-1].Demote) != 2 {
		t.Fatal("demotion")
	}
}

func TestGMGuildMembership(t *testing.T) {
	s, g, db, _ := guildFixture(t)
	q := s.saves.queue
	wait := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
	send := func(i int, cmd string) string {
		p := s.links[i]
		v := s.observer(p)
		v.login.State.Debugger = 1
		out, ok := s.gmCommand(p, v, request{now: time.Unix(321, 0)}, cmd)
		if !ok {
			t.Fatal(cmd)
		}
		return out
	}
	a, b := s.observer(s.links[0]), s.observer(s.links[1])
	if send(1, "addGuildMember 10001") != "" || b.guildWrite == nil {
		t.Fatal("join")
	}
	wait()
	if b.login.State.TitleID != 31 || len(g.Members) != 2 {
		t.Fatal("join state")
	}
	if send(0, "allocationTitle 32 2") == "" || send(0, "getOutYou 88") == "" {
		t.Fatal("bad target")
	}
	send(0, "allocationTitle 3 2")
	wait()
	if b.login.State.TitleID != 3 {
		t.Fatal("assign")
	}
	db.failure = storage.ErrConflict
	send(0, "changeMaster 2")
	if a.guildWrite == nil || a.guildWrite != b.guildWrite {
		t.Fatal("barriers")
	}
	wait()
	if g.Leader != a.lock.Key || a.login.State.TitleID != 0 || b.login.State.TitleID != 3 || a.guildWrite != nil || b.guildWrite != nil {
		t.Fatal("rollback")
	}
	db.failure = nil
	send(0, "changeMaster 2")
	wait()
	if g.Leader != b.lock.Key || a.login.State.TitleID != 3 || b.login.State.TitleID != 0 {
		t.Fatal("transfer")
	}
	for i := 3; i <= 8; i++ {
		g.Members = append(g.Members, storage.GuildMember{Sequence: int32(i), Title: 31, Key: character.Key{Account: character.AccountID(fmt.Sprint("offline", i))}})
	}
	send(1, "getOutYou 8")
	wait()
	if len(g.Members) != 7 || db.changes[4].Sequence != 8 {
		t.Fatal("offline")
	}
	send(1, fmt.Sprintf("delGuildMember %d", a.presence.Actor.Number()))
	wait()
	if a.login.State.GuildID != -1 || len(g.Members) != 6 {
		t.Fatal("remove")
	}
}

func TestGMGuildEdits(t *testing.T) {
	s, g, db, _ := guildFixture(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Debugger = 1
	send := func(command string) string {
		out, handled := s.gmCommand(p, v, request{now: time.Unix(321, 0)}, command)
		if !handled {
			t.Fatal(command)
		}
		return out
	}
	q := s.saves.queue
	wait := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
	for _, bad := range []string{"addGuildTitle 10001 bad 1 32", "addGuildTitle 10001 bad x 2", "delGuildTitle 10001 -2", "changeGuildName single"} {
		if send(bad) == "" || len(q.pending) != 0 {
			t.Fatal(bad)
		}
	}
	if send("addGuildTitle 10001 新职 7 0") != "" || g.Titles[0] != "leader" || send("delGuildTitle") == "" {
		t.Fatal("pending")
	}
	wait()
	if g.Titles[0] != "新职" || g.Permissions[0] != 7 || v.guildTitle != "新职" {
		t.Fatal(g.Titles, v.guildTitle)
	}
	send("changeGuildName 家族 大厅")
	wait()
	if g.Name != "家族" || g.Room != "大厅" || g.Updated != 321 || v.guildName != g.Name {
		t.Fatal(g.Name, g.Room, v.guildName)
	}
	send("delGuildTitle 10001 31")
	wait()
	if g.Titles[31] != "" || g.Titles[0] == "" {
		t.Fatal("single delete")
	}
	db.failure = storage.ErrConflict
	send("delGuildTitle 10001 -1")
	wait()
	if g.Titles[0] == "" || len(db.changes) != 4 || !db.changes[3].ClearTitles {
		t.Fatal("rollback")
	}
	db.failure = nil
	send("addGuildTitle 10001 测试 -1 31")
	wait()
	if g.Permissions[31] != 255 || db.changes[4].Permissions != 255 {
		t.Fatal("permission byte")
	}
	send("delGuildTitle")
	wait()
	if g.Titles != [32]string{} || g.Permissions != [32]int32{} || v.guildTitle != "" || len(db.changes) != 6 {
		t.Fatal("clear")
	}
}

func TestGMGlobalFlags(t *testing.T) {
	_, v, send := gmFixture(t)
	v.login.State.GlobalFlags[15] = 1
	v.vars.temporary[7] = 1
	for _, tc := range [][2]string{
		{"setglobalflg 511", "Global flag 511 = 1"}, {"setglobalflg 511", "Global flag 511 = 1"},
		{"checkglobalflg 511", "Global flag 511 = 1"},
		{"tcheckglobalflg 255", "Temporary flag 255 = 0"},
		{"tsetglobalflg 255", "Temporary flag 255 = 1"},
		{"resetglobalflg 511", "Global flag 511 = 0"},
		{"tcheckglobalflg 255", "Temporary flag 255 = 1"},
		{"tresetglobalflg 255", "Temporary flag 255 = 0"},
		{"setglobalflg 512", "GM command failed: invalid flag index."},
		{"tsetglobalflg 256", "GM command failed: invalid flag index."},
		{"resetglobalflg -1", "GM command failed: invalid flag index."},
		{"setglobalflg 0 x", "GM command failed: invalid flag index."},
	} {
		if got := send("[" + tc[0] + "]"); got != textPacket("Zd", tc[1]) {
			t.Fatal(tc, got)
		}
	}
	if v.login.State.GlobalFlags[15] != 1 || v.vars.temporary[7] != 1 {
		t.Fatal("neighbor")
	}
}
func TestGMGuildList(t *testing.T) {
	s, v, send := gmFixture(t)
	v.login.State.GuildID = 7
	g := &storage.Guild{ID: 7, Members: []storage.GuildMember{{Name: "甲|乙", Sequence: 8, Level: 15, Title: 2}, {Name: "丙", Sequence: 12, Title: 0, Online: 1}}}
	g.Titles[2], g.Permissions[2] = "成员", 64
	s.guilds = storage.GuildRegistry{7: g}
	s.cfg.messages[2218] = "%s %d %d %d"
	s.cfg.messages[2217] = "%d %s %d"
	for _, tc := range [][2]string{
		{"getGuildMemberList", gmChat("甲|乙 15 2 8", 0) + gmChat("丙 0 0 12", 0) + textPacket("Zd", "Guild 7: 2 members. ok")},
		{"getGuildTitleList 7", gmChat("2 成员 64", 4) + textPacket("Zd", "Guild 7: 1 titles. ok")},
		{"getGuildTitleList 9", textPacket("Zd", "Guild 9: 0 titles. guild not found")},
		{"getGuildMemberList -1", textPacket("Zd", "GM command failed: invalid guild ID.")},
	} {
		if got := send("[" + tc[0] + "]"); got != tc[1] {
			t.Fatal(tc, got)
		}
	}
}
