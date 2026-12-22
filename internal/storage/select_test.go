package storage

import (
	"database/sql"
	"errors"
	"reflect"
	"testing"
)

func TestSelectionLock(t *testing.T) {
	k, l, b := fixture()
	b.Main[32], b.Main[243], b.Main[244] = value(l.Bag), value(l.BankPets), value(l.BankItems)
	lock := Lock{k, "server", 123}
	for _, tc := range []struct {
		name        string
		held        bool
		count, fail int
	}{
		{"ok", false, 0, 0}, {"locked", true, 0, 0}, {"ip", false, 5, 0}, {"race", false, 0, 3}, {"lock2", false, 0, 4}, {"flags", false, 0, 5}, {"main", false, 0, 6}, {"items", false, 0, 10},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s := &script{owned: tc.held, ipCount: tc.count, fail: tc.fail, data: b, flags: Rows{{value(8), value(0)}}}
			s.selection = map[string]Rows{shortcutSQL: {{value(2), value(123)}, {value(0), value(0)}}}
			conn := &probe{script: s}
			db := &Store{sql.OpenDB(conn)}
			defer db.Close()
			got, err := db.SelectCharacter(t.Context(), lock, "ip", 5, l.Skills)
			if tc.name != "ok" {
				var held AccountLocked
				if err == nil || conn.rollbacks != 1 || conn.commits != 0 || tc.held && !errors.As(err, &held) || tc.count == 5 && !errors.Is(err, ErrIPLimit) || got.Bundle.Main[49].Valid {
					t.Fatal(err, s.calls)
				}
				return
			}
			if err != nil || got.Shortcuts != (Shortcuts{0, -1, 123}) || got.Lock != lock || got.Limits != l || got.Trial != 8 || !reflect.DeepEqual(got.Bundle, b) || conn.commits != 1 {
				t.Fatal(err, s.calls, got.Limits)
			}
			s.missUnlock = true
			n := len(s.calls)
			if err = db.UnlockSelection(t.Context(), lock); err != nil || len(s.calls) != n+1 || s.calls[n] != "DELETE FROM tbl_lock WHERE "+owned {
				t.Fatal(err, s.calls)
			}
		})
	}
}
