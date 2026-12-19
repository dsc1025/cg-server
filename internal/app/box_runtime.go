package app

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
)

type boxGroup struct {
	key    resource.DungeonKey
	target int32
	filled bool
	items  map[game.Handle[game.Object]]bool
}

type boxRuntime struct {
	entries               []boxGroup
	current, target, next int32
	roll                  func(int32, int32) int32
}

func (b *boxRuntime) remove(h game.Handle[game.Object]) {
	for i := range b.entries {
		g := &b.entries[i]
		if g.items[h] {
			delete(g.items, h)
			b.current--
			return
		}
	}
}

func (s *server) syncBoxes(limit int32) {
	b, d := &s.boxes, s.cfg.data
	active := d.Dungeons.Keys()
	for i := range b.entries {
		g := &b.entries[i]
		if g.target == 0 || d.Dungeons.Contains(g.key) {
			continue
		}
		for h := range g.items {
			s.world.ReleaseGround(h)
		}
		b.current -= int32(len(g.items))
		b.target -= g.target
		*g = boxGroup{}
	}
	for _, key := range active {
		if slices.ContainsFunc(b.entries, func(g boxGroup) bool { return g.target > 0 && g.key == key }) {
			continue
		}
		i := slices.IndexFunc(b.entries, func(g boxGroup) bool { return g.target == 0 })
		if i < 0 && len(b.entries) >= int(limit) {
			break
		}
		for _, cfg := range d.Dungeon.Configs {
			if cfg.Fields[0] != key.Config || cfg.Fields[51] <= 0 {
				continue
			}
			g := boxGroup{key: key, target: cfg.Fields[51], items: make(map[game.Handle[game.Object]]bool)}
			if i < 0 {
				b.entries = append(b.entries, g)
			} else {
				b.entries[i] = g
			}
			b.target += g.target
			break
		}
	}
}

func (s *server) generateBox(initial bool, now int32) {
	b, d := &s.boxes, s.cfg.data
	var candidates []*boxGroup
	for i := 0; i < min(len(b.entries), int(b.target)); i++ {
		g := &b.entries[i]
		if g.target > int32(len(g.items)) && g.filled != initial {
			candidates = append(candidates, g)
		}
	}
	if len(candidates) == 0 {
		return
	}
	g := candidates[b.roll(0, int32(len(candidates)-1))]
	var floors []uint32
	for loc, m := range d.Maps {
		if loc.Group == 1 && m != nil && m.Sequence == g.key.Sequence && m.DungeonID == g.key.Config {
			floors = append(floors, loc.Floor)
		}
	}
	if len(floors) == 0 {
		return
	}
	slices.Sort(floors)
	loc := resource.Location{Group: 1, Floor: floors[s.itemRoll(0, len(floors)-1)]}
	m := d.FindMap(loc)
	if m == nil || m.Width <= 1 || m.Height <= 1 {
		return
	}
	for range 10 {
		x, y := b.roll(1, int32(m.Width-1)), b.roll(1, int32(m.Height-1))
		if !d.Walkable(loc, int(x), int(y)) {
			continue
		}
		id := int32(18002)
		switch n := b.roll(0, 99); {
		case n == 0:
			id = 18003
		case n < 3:
			id = 18004
		}
		item := character.NewItem(id, now, d, s.cfg.primary, s.itemRoll)
		if item == nil {
			return
		}
		item.Text[6] = ""
		item.Fields[72] = int32(float64(m.EncounterLevel)*0.1 + 1)
		item.Fields[1] += int32(s.itemRoll(0, 1))
		h, ok := s.world.PlaceBox(game.Cell{Map: 1, Floor: int32(loc.Floor), X: x, Y: y}, item, now)
		if ok {
			g.items[h] = true
			b.current++
			if int32(len(g.items)) >= g.target {
				g.filled = true
			}
			s.fieldPetNotice(h, false)
		}
		return
	}
}

func (s *server) tickBoxes(t game.Tick) error {
	limit := s.cfg.setup.Numbers["itemboxentrynum"]
	if t.Draining || limit <= 0 || s.cfg.data.Dungeons == nil {
		return nil
	}
	s.syncBoxes(limit)
	b := &s.boxes
	if b.target > limit {
		return errors.New("box target exceeds entry capacity")
	}
	now := int32(t.Game.Unix())
	if b.next <= now {
		if b.current < b.target {
			s.generateBox(false, now)
		}
		b.next = now + s.cfg.data.GeneRates.Wait(b.current, b.target)
	}
	s.generateBox(true, now)
	return nil
}
