package storage

import (
	"context"
	"database/sql"
	"strings"
	"testing"
)

func TestLookupAccount(t *testing.T) {
	row := []Cell{{"alice", true}, {"id", true}, value(1), value(1), value(1), value(0), value(8), value(0), value(0), {"旅人", true}, value(2), value(3), value(4), value(5), value(6), {"alice", true}}
	s := &script{selection: map[string]Rows{byCDKey: {row, row}, byAccount: nil, readID: {{row[1]}}, conflictID: {{row[0]}}}}
	p := &probe{script: s}
	db := &Store{sql.OpenDB(p)}
	defer db.Close()
	ctx := t.Context()
	out, e := db.LookupAccount(ctx, "alice", true)
	if e != nil || strings.Count(out, "Name=旅人") != 2 || strings.Count(out, "TrialFlg=8") != 1 {
		t.Fatal(out, e)
	}
	if out, e = db.LookupAccount(ctx, "missing", false); e != nil || out != "" {
		t.Fatal(out, e)
	}
	for range 80 {
		s.selection[byAccount] = append(s.selection[byAccount], row[:9])
	}
	if out, e = db.LookupAccount(ctx, "id", false); e != nil || len(out) >= 4096 || !strings.Contains(out, "Additional matches omitted:") {
		t.Fatal(len(out), e)
	}
	if db.ChangeAccountID(ctx, "alice", "taken") == nil || len(s.writes) > 0 {
		t.Fatal("conflict")
	}
	s.selection[conflictID] = nil
	if db.ChangeAccountID(ctx, "alice", "id") != nil || db.ChangeAccountID(ctx, "alice", "new") != nil || len(s.writes) != 1 || s.writes[0][0].Value != "new" {
		t.Fatal(s.calls)
	}
	timeout, cancel := context.WithTimeout(ctx, 0)
	defer cancel()
	if db.ChangeAccountID(timeout, "alice", "late") == nil || len(s.writes) != 1 {
		t.Fatal("late change")
	}
}
