package storage

import (
	"database/sql"
	"errors"
	"strings"
	"testing"
	"time"
)

func TestRegistrationTransactions(t *testing.T) {
	p := RegistrationPolicy{true, 60, 5}
	now := func() time.Time { return time.Unix(57610, 0) }
	for _, tc := range []struct {
		name                  string
		failure               int
		last, used            int
		duplicate, commitFail bool
		want                  RegistrationResult
	}{
		{"success", 0, 57000, 4, false, false, RegistrationResult{"ok", 4, 60}},
		{"duplicate", 0, 0, 0, true, false, RegistrationResult{"duplicate", 5, 0}},
		{"missing table", 1, 0, 0, false, false, RegistrationResult{Status: "error"}},
		{"bad quota", 2, 0, 0, false, false, RegistrationResult{Status: "error"}},
		{"lookup", 3, 0, 0, false, false, RegistrationResult{"error", 5, 0}},
		{"insert", 4, 0, 0, false, false, RegistrationResult{"error", 5, 0}},
		{"update", 5, 0, 0, false, false, RegistrationResult{"error", 5, 0}},
		{"commit", 0, 0, 0, false, true, RegistrationResult{"error", 5, 0}},
		{"midnight", 0, 57599, 5, false, false, RegistrationResult{"cooldown", 5, 49}},
		{"daily", 0, 57601, 5, false, false, RegistrationResult{"limit", 0, 86390}},
		{"future", 0, 57611, 1, false, false, RegistrationResult{Status: "error"}},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s := &script{fail: tc.failure, quota: Rows{{value(tc.last), value(tc.used)}}, exists: tc.duplicate}
			conn := &probe{script: s}
			if tc.commitFail {
				conn.commitErr = errors.New("commit failed")
			}
			db := &Store{sql.OpenDB(conn)}
			defer db.Close()
			got := db.register(t.Context(), p, "127.0.0.1", "Demo", "abc123", now)
			if got != tc.want {
				t.Fatal(got, s.calls)
			}
			if got.Status == "ok" {
				if conn.commits != 1 || !strings.HasSuffix(s.calls[1], "FOR UPDATE") || len(s.writes) != 3 || s.writes[1][2].Value != accountDigest("Demo", "abc123") || s.writes[2][1].Value != int64(1) {
					t.Fatal("transaction")
				}
			} else if !tc.commitFail && conn.rollbacks != 1 {
				t.Fatal("missing rollback")
			}
		})
	}
}
func TestRegistrationInfo(t *testing.T) {
	s := &script{}
	db := &Store{sql.OpenDB(&probe{script: s})}
	defer db.Close()
	p := RegistrationPolicy{true, 60, 5}
	if r := db.Registration(t.Context(), p, "ip", "", ""); r != (RegistrationResult{"ok", 5, 0}) || len(s.calls) != 1 || s.calls[0] != quotaQuery {
		t.Fatal(r, s.calls)
	}
	p.Enabled = false
	if r := db.Registration(t.Context(), p, "ip", "name", "pass"); r.Status != "disabled" || len(s.calls) != 1 {
		t.Fatal(r)
	}
}
