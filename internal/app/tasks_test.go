package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestTaskOwnership(t *testing.T) {
	for mode := range 3 {
		table := session.NewTable(6, "", 0)
		e := table.Attach("a", 0, false)
		q, err := newTasks(t.Context(), table, 1, 1, func(ctx context.Context, n int) (int, error) { return n + 1, nil })
		if err != nil {
			t.Fatal(err)
		}
		if !q.submit(e.ID, 1) || q.submit(e.ID, 2) {
			t.Fatal("submission")
		}
		switch mode {
		case 1:
			table.Release(e.ID)
			next := table.Attach("b", 0, false)
			if q.submit(next.ID, 2) {
				t.Fatal("capacity")
			}
		case 2:
			e.BeginAuth("a")
		}
		q.pool.Stop()
		<-q.pool.Done()
		calls := 0
		finish := func(got *session.Entry, n, v int, err error) {
			calls++
			if (got != nil) != (mode == 0) || n != 1 || v != 2 || err != nil {
				t.Fatal(mode)
			}
		}
		q.collect(finish)
		q.collect(finish)
		if calls != 1 || len(q.pending) != 0 {
			t.Fatal(calls)
		}
	}
}
