package game

import (
	"slices"
	"testing"
	"time"
)

func TestClocks(t *testing.T) {
	start := time.Date(2026, 12, 31, 23, 59, 59, 0, time.UTC)
	var fired []int64
	s := Schedule{[]int{1}, []int{1}, []int{0}, []int{0}}
	l, e := NewLoop(start, time.Second, map[Phase]Step{SpawnNPC: func(tick Tick) error {
		fired = append(fired, tick.Wall.Unix()-start.Unix())
		if s.Matches(tick.Game) != !tick.Wall.Before(start) || tick.GameSeconds() != uint32(tick.Wall.Unix()+1) {
			t.Fatal(tick)
		}
		return nil
	}})
	if e != nil {
		t.Fatal(e)
	}
	for _, d := range []time.Duration{1, -1, 1, 2} {
		if e := l.Step(start.Add(d * time.Second)); e != nil {
			t.Fatal(e)
		}
	}
	if !slices.Equal(fired, []int64{1, -1, 1, 2}) || Elapsed(1, 0xffffffff) != 2 || matches(append(make([]int, 24), 5), 24, 5) {
		t.Fatal(fired)
	}
}
