package storage

import (
	"database/sql"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
)

func TestDeleteTransaction(t *testing.T) {
	k := character.Key{Account: "alice", Registration: 62}
	for fail := 0; fail <= 13; fail++ {
		s := &script{fail: fail, selection: map[string]Rows{deleteTargetSQL: {{value(1)}}}}
		conn := &probe{script: s}
		db := &Store{sql.OpenDB(conn)}
		err := db.DeleteCharacter(t.Context(), k)
		db.Close()
		if fail != 0 {
			if err == nil || conn.rollbacks != 1 || conn.commits != 0 || len(s.calls) != fail {
				t.Fatal(fail, err, s.calls)
			}
			continue
		}
		if err != nil || len(s.calls) != 13 || conn.commits != 1 {
			t.Fatal(err, s.calls)
		}
		for i, table := range []string{"character", "item", "pet", "skill", "addressbook"} {
			if !strings.Contains(s.calls[i+2], "tbl_"+table+"_bak SELECT * FROM tbl_"+table+byKey) {
				t.Fatal(s.calls)
			}
		}
		for i, table := range []string{"character", "skill", "addressbook", "item", "pet", "character_shortcut"} {
			if s.calls[i+7] != "DELETE FROM tbl_"+table+byKey {
				t.Fatal(s.calls)
			}
		}
		for _, args := range s.writes {
			if args[0].Value != "alice" || args[1].Value != int64(62) {
				t.Fatal(args)
			}
		}
	}
	for _, held := range []bool{true, false} {
		s := &script{owned: held, selection: map[string]Rows{deleteTargetSQL: nil}}
		db := &Store{sql.OpenDB(&probe{script: s})}
		err := db.DeleteCharacter(t.Context(), k)
		db.Close()
		if held && !errors.Is(err, ErrConflict) || !held && !errors.Is(err, ErrCharacterMissing) || len(s.writes) != 0 {
			t.Fatal(err, s.calls)
		}
	}
}
