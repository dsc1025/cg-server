package game

import (
	"errors"
	"math"
)

type Capacity struct {
	Connections, Dummies, Pets, NPCs int
	Objects, Items, Battles          int
	Dungeons, MapJobs                int
}

type Range struct {
	Base, Count int
}

type Layout struct {
	Connections, Players, Pets, NPCs Range
	Objects, Items, Battles          Range
	Dungeons, MapJobs                Range
}

func (c Capacity) Layout() (Layout, error) {
	for _, n := range []int{c.Connections, c.Dummies, c.Pets, c.NPCs, c.Objects, c.Items, c.Battles, c.Dungeons, c.MapJobs} {
		if n < 0 || n > math.MaxInt32 {
			return Layout{}, errors.New("capacity outside signed 32-bit range")
		}
	}
	players := int64(c.Connections) + int64(c.Dummies)
	if players == 0 || c.Pets == 0 || c.Objects == 0 || c.Items == 0 || c.Battles == 0 ||
		players+int64(c.Pets)+int64(c.NPCs) > math.MaxInt32 {
		return Layout{}, errors.New("invalid world capacity")
	}
	return Layout{
		Connections: Range{0, c.Connections},
		Players:     Range{0, int(players)},
		Pets:        Range{int(players), c.Pets},
		NPCs:        Range{int(players) + c.Pets, c.NPCs},
		Objects:     Range{0, c.Objects},
		Items:       Range{0, c.Items},
		Battles:     Range{0, c.Battles},
		Dungeons:    Range{0, c.Dungeons},
		MapJobs:     Range{0, c.MapJobs},
	}, nil
}
