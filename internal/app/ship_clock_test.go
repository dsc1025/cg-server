package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestShipRoundClock(t *testing.T) {
	s := &server{}
	s.cfg.data = &resource.Data{}
	s.cfg.setup.Numbers = map[string]int32{"fdnum": 1, "petnum": 1, "objnum": 1, "itemnum": 1, "battlenum": 1}
	s.cfg.data.Travel.Ships = map[int32]resource.Ship{
		10: {Fields: [34]int32{0: 10, 18: 1, 19: 2, 20: 10, 21: 30, 22: 1, 23: 20, 24: 60}},
		11: {Fields: [34]int32{0: 11, 18: 1}},
	}
	if err := s.initWorld(); err != nil {
		t.Fatal(err)
	}
	r := eventRun{server: s}
	if _, allowed, ok := r.shipValue("shipchartake11,1"); !ok || allowed != 0 || len(s.ships) != 1 {
		t.Fatal("empty route")
	}
	var wall time.Time
	var harbor, boarding, seconds int32
	calls := 0
	loop, err := game.NewLoop(time.Unix(0, 0), 10*time.Second, map[game.Phase]game.Step{
		game.Ships: s.tickShips,
		game.NPCEvents: func(tick game.Tick) error {
			calls++
			if !tick.Wall.Equal(wall) || !tick.Game.Equal(wall.Add(10*time.Second)) || tick.Game.Nanosecond() != 123456000 {
				t.Fatal(tick)
			}
			r.now = tick.Game
			ship, value, ok := r.shipValue("shipchartake10,2")
			_, left, _ := r.shipValue("shipgetstoptime10")
			if !ok || ship.Harbor != harbor || value != boarding || left != seconds {
				t.Fatal(wall.Unix(), ship.Harbor, value, left)
			}
			return nil
		},
	})
	if err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct {
		unix              int64
		port, allow, left int32
	}{
		{90, 1, 0, 45}, {120, 1, 0, 15}, {135, 2, 1, 95}, {155, 2, 0, 75}, {215, 2, 0, 15}, {230, 1, 0, 55},
		{1<<31 - 10, 1, 0, 295 - 1<<31}, {1<<32 + 239, 1, 0, 46}, {1<<32 + 240, 1, 0, 45},
	} {
		wall = time.Unix(tc.unix, 123456000)
		harbor, boarding, seconds = tc.port, tc.allow, tc.left
		before := calls
		if err := loop.Step(wall); err != nil || calls != before+1 {
			t.Fatal(tc, err)
		}
	}
}
