package storage

import (
	"database/sql"
	"strings"
	"testing"
)

func TestInstanceRecovery(t *testing.T) {
	for _, tc := range []struct {
		name         string
		acquired, id int
		fail         int
		ok           bool
	}{
		{"busy", 0, 7, 0, false},
		{"delete error", 1, 7, 3, false},
		{"lost ownership", 1, 8, 0, false},
		{"recovered", 1, 7, 0, true},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s := &script{fail: tc.fail, selection: map[string]Rows{
				takeInstance: {{value(tc.acquired)}},
				instanceID:   {{value(7)}},
				ownerID:      {{value(tc.id)}},
			}}
			p := &probe{script: s}
			db := &Store{sql.OpenDB(p)}
			defer db.Close()
			g, n, err := db.StartInstance(t.Context(), "local")
			if g != nil {
				g.Close()
			}
			if (err == nil) != tc.ok || (g != nil) != tc.ok || db.db.Stats().InUse != 0 {
				t.Fatal(err, s.calls)
			}
			if tc.acquired == 0 {
				if len(s.calls) != 1 || p.commits != 0 {
					t.Fatal("busy instance changed locks")
				}
				return
			}
			if !tc.ok {
				if p.rollbacks != 1 || n != 0 || p.commits != 0 {
					t.Fatal("failed recovery committed", s.calls)
				}
				return
			}
			if n != 1 || p.commits != 1 || len(s.writes) != 1 || s.writes[0][0].Value != "local" {
				t.Fatal(n, s.writes)
			}
			for _, clause := range []string{"LEFT JOIN tbl_lock2", "i.CdKey=l.CdKey", "l.ServerName", "l.RegistNumber>=0", "l.LoginTime>0"} {
				if !strings.Contains(s.calls[2], clause) {
					t.Fatal(s.calls)
				}
			}
		})
	}
}
