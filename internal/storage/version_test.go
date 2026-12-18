package storage

import (
	"database/sql"
	"strings"
	"testing"
)

func TestUpgrade(t *testing.T) {
	for _, tc := range []struct {
		mode    int32
		version int64
		table   string
	}{{1, 4, "tbl_product"}, {2, 6, "tbl_product"}, {4, 7, "tbl_puk2"}, {5, 8, "tbl_puk3"}} {
		for miss := 0; miss <= 2; miss++ {
			s := &script{noChange: miss}
			p := &probe{script: s}
			db := &Store{sql.OpenDB(p)}
			err := db.Upgrade(t.Context(), "alice", "key", tc.mode, 123)
			db.Close()
			if miss > 0 {
				if err == nil || p.rollbacks != 1 || p.commits != 0 || len(s.writes) != miss {
					t.Fatal(miss, err)
				}
			} else if err != nil || p.commits != 1 || s.writes[0][0].Value != tc.version || !strings.Contains(s.calls[1], tc.table) || s.writes[1][2].Value != "key" {
				t.Fatal(tc, err, s.calls)
			}
		}
	}
}
func TestAccountVersion(t *testing.T) {
	const trial = "SELECT TrialFlg FROM tbl_user WHERE CdKey=? FOR UPDATE"
	const product = "SELECT UseFlg FROM tbl_product WHERE ProductKey=? FOR UPDATE"
	for _, i := range []int{-1, 0, 1} {
		s := &script{selection: map[string]Rows{trial: nil, product: nil}}
		if i >= 0 {
			s.selection[trial] = Rows{{value(i)}}
			s.selection[product] = Rows{{value(i)}}
		}
		db := &Store{sql.OpenDB(&probe{script: s})}
		a, b := db.SetTrial(t.Context(), "alice", 0), db.ResetProduct(t.Context(), "key")
		if (a == nil) != (i >= 0) || (b == nil) != (i >= 0) || len(s.writes) != 2*max(i, 0) {
			t.Fatal(i, a, b)
		}
		if db.SetTrial(t.Context(), "alice", 9) == nil || db.Upgrade(t.Context(), "alice", "key", 3, 123) == nil {
			t.Fatal("invalid version")
		}
		db.Close()
	}
}
