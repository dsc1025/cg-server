package storage

import (
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestMoveCharacter(t *testing.T) {
	k := character.Key{Account: "z", Registration: 7}
	for _, mode := range []string{"ok", "full", "locked", "retry", "orphan", "missing", "release", "relation", "overflow"} {
		t.Run(mode, func(t *testing.T) {
			s := &script{selection: map[string]Rows{sequenceSQL: {{value(15)}}, occupiedSQL: {{value(0)}}}}
			for _, table := range []string{"tbl_character", "tbl_item", "tbl_pet", "tbl_skill", "tbl_addressbook", "tbl_character_shortcut"} {
				s.selection["SELECT 1 FROM "+table+byKey+" LIMIT 1 FOR UPDATE"] = nil
			}
			switch mode {
			case "full":
				s.selection[occupiedSQL] = Rows{{value(0)}, {value(1)}}
			case "locked":
				s.fail = 2
			case "retry":
				s.noChange = 13
			case "orphan":
				s.selection["SELECT 1 FROM tbl_pet"+byKey+" LIMIT 1 FOR UPDATE"] = Rows{{value(1)}}
			case "missing":
				s.selection[sequenceSQL] = nil
			case "release":
				s.noChange = 20
			case "relation":
				s.fail = 18
			case "overflow":
				s.selection[sequenceSQL] = Rows{{value(2147483647)}}
			}
			p := &probe{script: s}
			db := &Store{sql.OpenDB(p)}
			defer db.Close()
			n, err := db.MoveCharacter(t.Context(), k, "a")
			if mode != "ok" {
				if err == nil || p.rollbacks != 1 || p.commits != 0 || n != 0 {
					t.Fatal(mode, err, s.calls)
				}
				return
			}
			if err != nil || n != 16 || p.commits != 1 || len(s.writes) != 11 || s.writes[0][0].Value != "a" || s.writes[3][2].Value != int64(1) || s.writes[5][2].Value != "a" || s.writes[5][3].Value != "a" || s.writes[5][4].Value != "z" {
				t.Fatal(n, err, s.writes)
			}
		})
	}
}
