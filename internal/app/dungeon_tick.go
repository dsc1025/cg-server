package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) cancelDungeons() {
	s.dungeonWorkers.Stop()
	clear(s.dungeonBuilds[:])
}

func (s *server) tickDungeons(ctx context.Context, t game.Tick) error {
	d, w := s.cfg.data, &s.dungeonWorkers
	if t.Draining || d.Dungeons == nil || ctx.Err() != nil {
		return nil
	}
	now := t.Game
	clock := now.Minute()*60 + now.Second() + 1
	if clock != s.dungeonClock {
		s.dungeonClock = clock
		if w.Queue != nil {
			w.Queue.Schedule(d, now)
		}
		for _, e := range s.dungeonExpiry {
			if d.Dungeons.Lifetime(e.DungeonKey) == e {
				e.Deadline = 1
			}
		}
		clear(s.dungeonExpiry)
		s.dungeonExpiry = s.dungeonExpiry[:0]
		if !s.processDungeonExpiry(now, true) {
			return errors.New("dungeon cleanup failed")
		}
	}
	if w.Queue == nil {
		return nil
	}
	for i, b := range s.dungeonBuilds {
		if b != nil {
			done, err := w.Finish(d, b, int32(now.Unix()))
			if !done {
				continue
			}
			s.dungeonBuilds[i] = nil
			if err != nil {
				s.cfg.events.print("[迷宫] 生成失败 worker=%d err=%v", i, err)
			} else {
				s.syncBoxes(s.cfg.setup.Numbers["itemboxentrynum"])
			}
		}
		next, err := w.Start(ctx, d, i, "", random.Dungeon{}, func(loc resource.Location, x, y int) bool {
			_, used := d.Warps[resource.Point{Location: loc, X: x, Y: y}]
			return !used
		})
		if err != nil {
			s.cfg.events.print("[迷宫] 无法生成 worker=%d err=%v", i, err)
		}
		s.dungeonBuilds[i] = next
	}
	return nil
}
