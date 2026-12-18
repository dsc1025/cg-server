package storage

import (
	"database/sql"
	"errors"
	"testing"
)

func loginUser(password string) Rows {
	return Rows{{{"alice", true}, {"alice", true}, {password, true}, value(1), value(1), value(7)}}
}
func TestAuthStorage(t *testing.T) {
	for _, tc := range []struct {
		label, password string
		count, limit    int
		want            error
		writes          int
	}{
		{"plain", "secret", 4, 5, nil, 1}, {"digest", accountDigest("alice", "secret"), 0, 0, nil, 0}, {"wrong", "wrong", 0, 5, ErrRejected, 0}, {"full", "secret", 5, 5, ErrIPLimit, 0}, {"disabled limit", "secret", 9, 0, nil, 1},
	} {
		t.Run(tc.label, func(t *testing.T) {
			s := &script{users: loginUser(tc.password), ipCount: tc.count}
			conn := &probe{script: s}
			db := &Store{sql.OpenDB(conn)}
			defer db.Close()
			bad, err := db.Authenticate(t.Context(), "alice", "secret", "ip", int32(tc.limit))
			if !errors.Is(err, tc.want) || len(s.writes) != tc.writes || err == nil && (bad != 7 || conn.commits != 1) || err != nil && conn.rollbacks != 1 {
				t.Fatal(bad, err, s.calls)
			}
			if tc.writes > 0 && s.writes[0][0].Value != accountDigest("alice", "secret") {
				t.Fatal("hash migration")
			}
		})
	}
	for _, s := range []*script{{users: append(loginUser("secret"), loginUser("secret")...)}, {users: loginUser("secret"), fail: 3}, {fail: 1}} {
		db := &Store{sql.OpenDB(&probe{script: s})}
		if _, err := db.Authenticate(t.Context(), "alice", "secret", "ip", 5); err == nil {
			t.Fatal("accepted failed auth")
		}
		db.Close()
	}
}

func TestLoginVersion(t *testing.T) {
	for _, tc := range []struct {
		pass  string
		trial int
		want  error
	}{
		{"secret", 8, nil}, {"secret", 7, ErrAccountVersion}, {"secret", 9, ErrAccountVersion}, {"secret", 0, ErrAccountVersion}, {"bad", 8, ErrRejected},
	} {
		s := &script{users: loginUser("secret"), flags: Rows{{value(tc.trial), value(1)}}}
		db := &Store{sql.OpenDB(&probe{script: s})}
		err := db.Login(t.Context(), "alice", tc.pass, "ip", 0)
		db.Close()
		if !errors.Is(err, tc.want) || tc.pass == "bad" && len(s.calls) != 1 || tc.pass == "secret" && len(s.calls) != 3 {
			t.Fatal(tc.trial, err, s.calls)
		}
	}
}
