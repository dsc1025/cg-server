package resource

import (
	"context"
	"errors"
	"math"

	"github.com/dsc1025/cg-server/internal/random"
)

var ErrDungeonGeneration = errors.New("dungeon floor attempts exhausted")

type GeneratedFloor struct {
	npcs                         []NPC
	conditionItem                int32
	selected                     *DungeonTemplate
	Map                          *Map
	Stairs                       [4]int
	Special                      [9][2]int
	Warps                        []DungeonWarp
	EncounterBase, EncounterStep int32
	Attempts                     int
}

func (d *Data) GenerateFloor(ctx context.Context, c *DungeonConfig, plan *DungeonPlan, base string, index int, id uint32, sequence int32, encounter uint16, previous Point, rng *random.Dungeon) (GeneratedFloor, error) {
	if d == nil || c == nil || plan == nil || rng == nil || id == 0 || id > math.MaxInt32 {
		return GeneratedFloor{}, errDungeonLayout
	}
	roll := func(a, b int) int { return int(rng.Floor.Between(int32(a), int32(b))) }
	for attempt := 1; attempt <= 11; attempt++ {
		if err := ctx.Err(); err != nil {
			return GeneratedFloor{}, err
		}
		f, ok := plan.OrdinaryFloor(c, d.tiles, base, index, roll)
		if !ok {
			return GeneratedFloor{}, errDungeonLayout
		}
		size := f.Width * f.Height
		m := &Map{ID: id, Name: f.Name, Width: f.Width, Height: f.Height, SourceFloor: -1, DungeonID: c.Fields[0], Sequence: sequence, EncounterLevel: f.Level, Tiles: make([]uint16, size), Objects: make([]uint16, size)}
		l, err := f.layout(ctx, m.Tiles, rng)
		if err != nil {
			return GeneratedFloor{}, err
		}
		if !l.walls(m.Objects, rng) {
			continue
		}
		for x := 0; x < m.Width; x++ {
			for y := 0; y < m.Height; y++ {
				i := y*m.Width + x
				if m.Tiles[i] == 0 {
					m.Tiles[i] = f.Tiles[1]
					if roll(0, 5) == 0 {
						m.Objects[i] = f.Tiles[2]
					}
				}
			}
		}
		if !d.Dungeon.Borders.autotiles(m, &rng.Shuffle, false) {
			continue
		}
		positions := dungeonPositions{m: m, tiles: d.tiles, rng: rng}
		if !positions.place(l, false) {
			continue
		}
		result := GeneratedFloor{Map: m, Attempts: attempt, EncounterBase: f.EncounterBase, EncounterStep: f.EncounterStep}
		for i, p := range positions.occupied {
			result.Stairs[i*2], result.Stairs[i*2+1] = p[0], p[1]
		}
		for i, enabled := range f.Special {
			result.Special[i] = [2]int{-1, -1}
			if enabled {
				if !positions.place(l, true) {
					ok = false
					break
				}
				result.Special[i] = positions.occupied[len(positions.occupied)-1]
			}
		}
		if !ok || !positions.decorate(l, c, f.Decorations) {
			continue
		}
		m.Encounters = make([]uint16, size)
		for i := range m.Encounters {
			m.Encounters[i] = encounter
		}
		result.Warps = plan.OrdinaryWarps(c, index, int(id), result.Stairs, previous)
		return result, nil
	}
	return GeneratedFloor{}, ErrDungeonGeneration
}
