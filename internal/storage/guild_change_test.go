package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
)

func TestGuildTransfer(t *testing.T) {
	key, _, b := fixture()
	next := character.Key{Account: "next", Registration: 7}
	c := GuildChange{Admin: true, ID: 10001, Server: 1, Member: next, Sequence: 5, Before: 31, After: 0, Transfer: &GuildTransfer{Leader: key, Actor: GuildMember{Key: key, Sequence: 1}}}
	for fail := 0; fail <= 3; fail++ {
		sc := &script{noChange: fail}
		p := &probe{script: sc}
		db, err := openPool(t.Context(), p)
		if err != nil {
			t.Fatal(err)
		}
		err = db.ChangeGuild(t.Context(), c)
		db.Close()
		if fail == 0 {
			if err != nil || p.commits != 1 || len(sc.calls) != 3 || !strings.Contains(sc.calls[2], "AND CdKey=? AND RegistNumber=?") {
				t.Fatal(err, sc.calls)
			}
		} else if err == nil || p.rollbacks != 1 || p.commits != 0 {
			t.Fatal(fail, err)
		}
	}
	for k, title := range map[character.Key]int{key: 31, next: 0} {
		snap := Snapshot{k, b}
		snap.data.Main[321] = value(4)
		if snap.WithGuildChange(c).data.Main[321] != value(title) || snap.data.Main[321] != value(4) {
			t.Fatal(k)
		}
	}
}

func TestGuildChanges(t *testing.T) {
	key, _, b := fixture()
	for _, tc := range []struct {
		change GuildChange
		guard  string
	}{
		{GuildChange{Member: key, Before: -1, After: 31, Sequence: 7}, "AND guildID=-1 AND EXISTS"},
		{GuildChange{Member: key, Before: 31, After: 5, Sequence: 7}, "AND guildID=? AND sequence=? AND titleID=?"},
		{GuildChange{Member: key, Before: 5, After: -1, Sequence: 7}, "AND guildID=? AND sequence=? AND titleID=?"},
		{GuildChange{Title: 0, Permissions: 159, Name: "chief"}, "titleName0=?,commition0=?"},
		{GuildChange{Title: -1, Name: "name", Room: "hall"}, "guildName=?,roomName=?"},
		{GuildChange{ClearTitles: true}, "titleName31='',commition31=0 WHERE guildID=? AND serverNumber=?"},
	} {
		c := tc.change
		c.ID, c.Server = 10001, 1
		script := new(script)
		p := &probe{script: script}
		db, err := openPool(t.Context(), p)
		if err != nil {
			t.Fatal(err)
		}
		if err := db.ChangeGuild(t.Context(), c); err != nil || p.commits != 1 || !strings.Contains(script.calls[0], tc.guard) {
			t.Fatal(c, err, script.calls)
		}
		script.noChange = 2
		if err := db.ChangeGuild(t.Context(), c); err == nil || p.rollbacks != 1 {
			t.Fatal("lost condition", c)
		}
		db.Close()
		if c.Member.Account == "" {
			continue
		}
		snap := Snapshot{key, b}
		snap.data.Main[320], snap.data.Main[321], snap.data.Main[322], snap.data.Main[323] = value(10001), value(int(c.Before)), value(7), value(12)
		after := snap.WithGuildChange(c)
		if snap.data.Main[321] == after.data.Main[321] || after.data.Main[321] != value(int(c.After)) {
			t.Fatal("title change", c)
		}
		if c.After == -1 && (after.data.Main[320] != value(-1) || after.data.Main[322] != value(-1)) {
			t.Fatal("leave")
		}
		if c.Before > 0 && c.After > 0 && after.data.Main[323] != value(12) {
			t.Fatal("title reset closeness")
		}
	}
}
