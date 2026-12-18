package game

import (
	"testing"
	"time"
)

func TestClocks(t *testing.T) {
	start := time.Date(2026, 12, 31, 23, 59, 59, 0, time.UTC)
	var count int
	s := Schedule{[]int{1}, []int{1}, []int{0}, []int{0}}
	l, e := NewLoop(start, time.Second, map[Phase]Step{SpawnNPC: func(tick Tick) error {
		count++
		if !s.Matches(tick.Game) || tick.GameSeconds() != uint32(tick.Wall.Unix()+1) {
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
	if count != 2 || Elapsed(1, 0xffffffff) != 2 || matches(append(make([]int, 24), 5), 24, 5) {
		t.Fatal(count)
	}
}
