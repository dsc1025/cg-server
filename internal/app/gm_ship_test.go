package app

import (
	"fmt"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMShip(t *testing.T) {
	s, _, send := gmFixture(t)
	p := s.links[0]
	vessel := resource.Ship{Fields: [34]int32{0: 10, 2: 1, 3: 21, 4: 22, 18: 1, 19: 2, 20: 10, 21: 30, 22: 1, 23: 20, 24: 60}}
	travel := &s.cfg.data.Travel
	travel.Ships = map[int32]resource.Ship{10: vessel}
	travel.Harbors = map[int32]resource.Harbor{2: {Fields: [7]int32{0: 2, 2: 1, 3: 13, 4: 14}}}
	s.ships = map[int32]*game.Ship{10: game.NewShip(vessel), 11: game.NewShip(resource.Ship{})}
	check := func(cmd, want string) {
		t.Helper()
		if got := send("[" + cmd + "]"); got != textPacket("Zd", want) {
			t.Fatal(cmd, got, want)
		}
	}
	transfer := func(cmd string, code int) { t.Helper(); check(cmd, fmt.Sprintf("SHIP TAKE code = %d", code)) }
	check("shiptimer 10 -1", "GM command failed: usage: [shiptimer ship-id harbor-id].")
	check("shipdown 10 1", "GM command failed: usage: [shipdown ship-id].")
	check("shiptake 10", "GM command failed: usage: [shiptake ship-id harbor-id].")
	check("shiptimer 11 2", "GM command failed: ship schedule unavailable.")
	check("shiptimer 10 3", "GM command failed: harbor not on route.")
	transfer("shiptake 99 1", 1)
	transfer("shiptake 10 2", 3)
	transfer("shipdown 10", 3)
	transfer("shiptake 10 1", 0)
	if cell(p) != (game.Cell{Floor: 1, X: 21, Y: 22}) {
		t.Fatal(cell(p))
	}
	tick := func(n int64) { s.tickShips(game.Tick{Game: time.Unix(n, 0)}) }
	tick(55)
	transfer("shipdown 10", 2)
	check("shiptimer 10 1", "Ship 10 to harbor 1: 95 seconds.")
	tick(85)
	check("shiptimer 10 2", "Ship 10 to harbor 2: 0 seconds.")
	tick(100)
	check("shiptimer 10 2", "Ship 10 to harbor 2: 0 seconds.")
	if s.ships[10].Seconds(100, 2, true) != 20 {
		t.Fatal("dwell")
	}
	transfer("shipdown 10", 0)
	if cell(p) != (game.Cell{Floor: 1, X: 13, Y: 14}) {
		t.Fatal(cell(p))
	}
	vessel.Fields[2] = 9999
	travel.Ships[10] = vessel
	transfer("shiptake 10 2", 5)
	if cell(p) != (game.Cell{Floor: 1, X: 13, Y: 14}) {
		t.Fatal("failed warp moved player")
	}
}
