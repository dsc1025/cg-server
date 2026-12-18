package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/game"
	"slices"
	"testing"
	"time"
)

func TestPartialStartup(t *testing.T) {
	injected := errors.New("startup failed")
	for failure := range 4 {
		var closed []int
		err := withLifetime(func(l *lifetime) error {
			for i := range 3 {
				if failure == i {
					return injected
				}
				w, e := game.NewWorkers(t.Context(), 1, 1, 1, 1, func(_ context.Context, v int) (int, error) { return v, nil })
				if e != nil {
					return e
				}
				l.own(func() (bool, error) {
					w.Stop()
					select {
					case <-w.Done():
						closed = append(closed, i)
						return true, nil
					case <-time.After(time.Second):
						t.Fatal("leaked worker")
						return true, nil
					}
				})
			}
			return injected
		}, time.Sleep)
		if !errors.Is(err, injected) || !slices.Equal(closed, []int{2, 1, 0}[3-failure:]) {
			t.Fatal(failure, closed, err)
		}
	}
}
func TestRetainUntilSaved(t *testing.T) {
	var l lifetime
	var waits []time.Duration
	attempts, release := 0, 0
	failure := errors.New("save pending")
	l.own(func() (bool, error) {
		if attempts != 3 {
			t.Fatal("early release")
		}
		release++
		return true, nil
	})
	l.own(func() (bool, error) {
		attempts++
		switch attempts {
		case 1:
			return false, failure
		case 2:
			return false, nil
		}
		return true, nil
	})
	wait := func(d time.Duration) { waits = append(waits, d) }
	if !errors.Is(l.shutdown(wait), failure) || l.shutdown(wait) != nil || release != 1 || !slices.Equal(waits, []time.Duration{time.Second, 10 * time.Millisecond}) {
		t.Fatal(attempts, release, waits)
	}
}
