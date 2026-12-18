package storage

import (
	"database/sql"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestCreateAndList(t *testing.T) {
	c := character.Creation{Name: "旅人", Fields: [12]int32{1, 100002, 10, 15, 15, 0, 0, 0, 10}}
	a, crystal, err := c.Initial("alice", character.CreationOptions{ItemLimit: 28}, character.Crystal{Fields: [79]int32{9200}}, 20)
	if err != nil {
		t.Fatal(err)
	}
	b, err := InitialBundle(a, crystal)
	if err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct {
		name        string
		dup, places Rows
		fail        int
		want        error
	}{
		{"ok", nil, Rows{{value(0)}}, 0, nil}, {"duplicate", Rows{{value(0)}}, nil, 0, ErrDuplicateName},
		{"occupied", nil, Rows{{value(1)}}, 0, ErrConflict}, {"full", nil, Rows{{value(0)}, {value(1)}}, 0, ErrConflict},
		{"sequence", nil, nil, 4, nil}, {"character", nil, nil, 5, nil}, {"crystal", nil, nil, 6, nil},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s := &script{selection: map[string]Rows{sequenceSQL: {{value(61)}}, duplicateSQL: tc.dup, occupiedSQL: tc.places}, fail: tc.fail, flags: Rows{{value(8), value(0)}}}
			conn := &probe{script: s}
			db := &Store{sql.OpenDB(conn)}
			defer db.Close()
			id, e := db.CreateCharacter(t.Context(), "alice", b, 30)
			if tc.fail != 0 || tc.want != nil {
				if e == nil || tc.want != nil && !errors.Is(e, tc.want) || conn.rollbacks != 1 || conn.commits != 0 || id != 0 {
					t.Fatal(e, s.calls)
				}
				return
			}
			if e != nil || id != 62 || len(s.writes) != 3 || conn.commits != 1 || b.Main[49] != value(0) || b.Items[0][92] != value(0) {
				t.Fatal(e, s.calls)
			}
			var stored CharacterRow
			for i, arg := range s.writes[1] {
				want := b.Main[i]
				if i == 49 {
					want = value(62)
				} else if i == 252 {
					want = value(30)
				}
				if arg.Value != want.Text {
					t.Fatal(i, arg.Value, want)
				}
				stored[i] = Cell{arg.Value.(string), true}
			}
			for i, arg := range s.writes[2] {
				want := b.Items[0][i]
				if i == 92 {
					want = value(62)
				}
				if arg.Value != want.Text {
					t.Fatal(i, arg.Value, want)
				}
			}
			row := stored.ListColumns()
			s.selection[listSQL] = Rows{row[:]}
			list, e := db.ListCharacters(t.Context(), "alice", "ip", 5)
			if e != nil || list.Locked || list.Trial != 8 || len(list.Entries) != 1 || list.Entries[0] != row {
				t.Fatal(e, list)
			}
			s.owned = true
			if l, e := db.ListCharacters(t.Context(), "alice", "ip", 5); e != nil || !l.Locked {
				t.Fatal(l, e)
			}
			s.owned = false
			s.ipCount = 5
			if l, e := db.ListCharacters(t.Context(), "alice", "ip", 5); e != nil || !l.Locked {
				t.Fatal(l, e)
			}
		})
	}
}
