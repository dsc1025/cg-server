package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestContracts(t *testing.T) {
	if len(contracts) != 23 || contracts[jobUNLOCK].input == contracts[jobUNLOCK_SELECTION].input {
		t.Fatal("contract table")
	}
	for k := jobAUTH; k.valid(); k++ {
		c := contracts[k]
		if c.name == "" || c.input == "" || c.order == "" || c.output == "" || c.callback == "" || c.release == "" {
			t.Fatal(k)
		}
		for mode := range 3 {
			table := session.NewTable(6, "", 1)
			entry := table.Attach("a", 0, false)
			fault := errors.New("failed")
			q, e := newTasks(t.Context(), table, 1, 1, func(_ context.Context, job jobKind) (string, error) {
				if mode == 1 {
					return "", fault
				}
				return contracts[job].output, nil
			})
			if e != nil || !q.submit(entry.ID, k) || q.submit(entry.ID, k) {
				t.Fatal(c.name, e)
			}
			if mode == 2 {
				table.Release(entry.ID)
			}
			q.pool.Stop()
			<-q.pool.Done()
			if q.collect(func(got *session.Entry, j jobKind, result string, err error) {
				if j != k || (got == nil) != (mode == 2) || (err == fault) != (mode == 1) || mode != 1 && result != c.output {
					t.Fatal(k, mode)
				}
			}) != 1 {
				t.Fatal(c.name)
			}
		}
	}
}
