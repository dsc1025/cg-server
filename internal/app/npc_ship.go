package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"strings"
)

func (s *server) tickShips(t game.Tick) error {
	now := int64(int32(t.GameTime().Unix()))
	for _, ship := range s.ships {
		ship.Advance(now)
	}
	return nil
}

func (r *eventRun) shipValue(key string) (*game.Ship, int32, bool) {
	for _, prefix := range []string{"shipchartake", "shipchardown", "shipgetstoptime"} {
		arg, found := strings.CutPrefix(key, prefix)
		if !found {
			continue
		}
		first, second, pair := strings.Cut(arg, ",")
		id, ok := eventInt(first)
		if !ok || pair != (prefix == "shipchartake") {
			return nil, 0, false
		}
		ship := r.ships[id]
		if prefix == "shipgetstoptime" {
			return ship, ship.Seconds(r.now.Unix(), 0, false), true
		}
		if pair {
			harbor, valid := eventInt(second)
			if !valid {
				return nil, 0, false
			}
			ok = ship.Docked() && ship.Harbor == harbor
		} else if ship.Docked() {
			_, ok = r.cfg.data.Travel.Harbors[ship.Harbor]
		} else {
			ok = false
		}
		if ok {
			return ship, 1, true
		}
		return ship, 0, true
	}
	return nil, 0, false
}
