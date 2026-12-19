package storage

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestGuildRegistryLoad(t *testing.T) {
	row := func(size int) []Cell {
		r := make([]Cell, size)
		for i := range r {
			r[i] = value(i)
		}
		return r
	}
	g, m, guardian := row(76), row(9), row(40)
	g[12] = value(-1)
	g[0], g[1], g[2], g[5] = value(10001), Cell{"a", true}, value(1), Cell{"family", true}
	m[3], m[4], m[8] = value(1), g[1], g[0]
	guardian[0], guardian[1] = g[0], value(2)
	data := func() []Rows { return []Rows{{g}, {m}, {guardian}} }
	script := &script{guildRows: data()}
	p := &probe{script: script}
	db, err := openPool(t.Context(), p)
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	all, err := db.LoadGuilds(t.Context())
	if err != nil {
		t.Fatal(err)
	}
	a := all[10001]
	if a == nil || a.Permissions[0] != 255 {
		t.Fatal("signed permission restore")
	}
	if len(all) != 1 || a == nil || a.Name != "family" || a.Sequence != 2 || a.Titles[31] != "73" || a.Permissions[31] != 74 || a.Mark != 75 || len(a.Members) != 1 || a.Members[0].Key != a.Leader || !a.Guardians[2].Active || a.Guardians[2].Fields[34] != 38 || a.Guardians[2].Type != 39 || p.commits != 1 {
		t.Fatal(a)
	}
	for i, want := range []int{76, 9, 40} {
		if got := strings.Count(strings.Split(script.calls[i], " FROM ")[0], ",") + 1; got != want {
			t.Fatal(i, got)
		}
	}
	guardian[1] = value(3)
	script.guildRows = data()
	if got, err := db.LoadGuilds(t.Context()); err == nil || got != nil || p.rollbacks != 1 {
		t.Fatal("invalid room", got, err)
	}
	script.guildRows = []Rows{{{{"leader", true}, value(5)}}}
	if name, count, err := db.GetGuild(t.Context(), 10001, 1); err != nil || name != "leader" || count != 5 {
		t.Fatal(name, count, err)
	}
}

func TestGuildCreationTransaction(t *testing.T) {
	req := GuildRequest{Leader: character.Key{Account: "a", Registration: 1}, Name: "family", Room: "room", Server: 1, Limit: 100, Sequence: 1}
	for fail := 0; fail <= 7; fail++ {
		script := &script{fail: fail, guildRows: []Rows{{{value(1)}}, {{value(10001)}, {value(10003)}}}}
		p := &probe{script: script}
		db, err := openPool(t.Context(), p)
		if err != nil {
			t.Fatal(err)
		}
		id, err := db.CreateGuild(t.Context(), req)
		db.Close()
		if fail > 0 {
			if err == nil || id != 0 || p.rollbacks != 1 || p.commits != 0 {
				t.Fatal(fail, err, id)
			}
			continue
		}
		if err != nil || id != 10002 || p.commits != 1 || len(script.writes) != 5 || !strings.Contains(script.calls[6], "AND guildID=-1") || !strings.Contains(script.calls[1], "reviewStatus IN (0,2)") {
			t.Fatal(id, err, script.calls)
		}
	}
}
