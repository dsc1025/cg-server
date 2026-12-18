package storage

import (
	"errors"
	"strings"
	"testing"
)

func TestSaveRollback(t *testing.T) {
	k, l, b := fixture()
	b.Main[320] = value(7)
	state, _ := b.Main.Decode()
	snap, e := b.Freeze(k, state)
	if e != nil {
		t.Fatal(e)
	}
	lock := Lock{k, "server", 123}
	for _, logout := range []bool{false, true} {
		p := &probe{script: &script{}}
		s, e := openPool(t.Context(), p)
		if e != nil {
			t.Fatal(e)
		}
		run := func() error { return s.persist(t.Context(), lock, snap, l, logout) }
		if !errors.Is(run(), ErrConflict) || len(p.script.writes) != 0 || p.rollbacks != 1 {
			t.Fatal("wrong lock")
		}
		p.script = &script{owned: true}
		if e = run(); e != nil || p.commits != 1 {
			t.Fatal(e)
		}
		queries := p.script.calls
		if strings.Contains(strings.Join(queries, " "), "DELETE FROM tbl_lock2") != logout || !strings.Contains(queries[0], owned+" FOR UPDATE") {
			t.Fatal("lock sequence")
		}
		if len(queries) != 15+2*btoi(logout) {
			t.Fatal(len(queries))
		}
		for i := 1; i <= len(queries); i++ {
			p.script = &script{owned: true, fail: i}
			if run() == nil || p.rollbacks != i+1 || p.commits != 1 || len(p.script.calls) != i {
				t.Fatal(i, p.rollbacks, p.commits)
			}
		}
		s.Close()
	}
}
func btoi(b bool) int {
	if b {
		return 1
	}
	return 0
}
