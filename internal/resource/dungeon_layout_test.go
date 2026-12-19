package resource

import (
	"context"
	"slices"
	"testing"

	"github.com/dsc1025/cg-server/internal/random"
)

func TestDungeonCorridor(t *testing.T) {
	p := FloorPlan{Width: 36, Height: 18, Border: 8, Tiles: [8]uint16{1, 0, 0, 11, 13, 12, 14, 15}}
	l := dungeonLayout{FloorPlan: p, rooms: []DungeonRoom{{3, 4, 8, 8}, {22, 4, 8, 8}}, tiles: make([]uint16, p.Width*p.Height)}
	for _, room := range l.rooms {
		for y := room.Y; y < room.Y+room.Height; y++ {
			for x := room.X; x < room.X+room.Width; x++ {
				l.tiles[y*p.Width+x] = 1
			}
		}
	}
	rng := random.New(12).NewDungeon()
	for i := range 2 {
		target, b := l.trace(i, 1+2*i, 4, 8, nil)
		if target != 1-i || b != (DungeonRoom{11, 4, 11, 8}) {
			t.Fatal(i, target, b)
		}
	}
	if target, _ := l.trace(0, 1, 4, 8, []bool{true, true}); target != -1 {
		t.Fatal("reconnected visited room")
	}
	ok, err := l.join(t.Context(), &rng.Shuffle)
	if !ok || err != nil || len(l.rooms) != 3 || !slices.Equal(l.links[2].neighbors, []int{0, 1}) || !l.links[0].directions[1] || !l.links[1].directions[3] {
		t.Fatal(l.rooms, l.links, err)
	}
	objects := make([]uint16, len(l.tiles))
	if !l.walls(objects, rng) {
		t.Fatal("walls")
	}
	for x := 3; x < 30; x++ {
		for y := 4; y < 12; y++ {
			i := y*p.Width + x
			wall := x == 3 || x == 29 || y == 4 || y == 11
			if l.tiles[i] != 1 || (objects[i] != 0) != wall {
				t.Fatal(x, y, l.tiles[i], objects[i])
			}
		}
	}
	if objects[4*p.Width+3] != 15 || objects[4*p.Width+4] != 11 || objects[7*p.Width+29] != 12 || objects[11*p.Width+8] != 13 || objects[7*p.Width+3] != 14 {
		t.Fatal("wall directions")
	}
}

func TestDungeonLayoutRetry(t *testing.T) {
	p := FloorPlan{Width: 48, Height: 42, Room: [4]int32{8, 12, 8, 12}, Border: 5, Tiles: [8]uint16{1, 0, 0, 11, 13, 12, 14, 15}, Variation: 1}
	rng := random.New(162).NewDungeon()
	ctx, cancel := context.WithCancel(t.Context())
	cancel()
	if _, err := p.layout(ctx, make([]uint16, p.Width*p.Height), rng); err != context.Canceled {
		t.Fatal(err)
	}
	l, err := p.layout(t.Context(), make([]uint16, p.Width*p.Height), rng)
	if err != nil {
		t.Fatal(err)
	}
	if _, ok := l.reachable(); !ok || len(l.rooms) < 3 {
		t.Fatal(l.rooms)
	}
	objects := make([]uint16, len(l.tiles))
	if !l.walls(objects, rng) {
		t.Fatal("variation")
	}
	again := random.New(162).NewDungeon()
	other, err := p.layout(t.Context(), make([]uint16, p.Width*p.Height), again)
	otherObjects := make([]uint16, len(objects))
	if err != nil || !other.walls(otherObjects, again) || !slices.Equal(l.rooms, other.rooms) || !slices.Equal(l.tiles, other.tiles) || !slices.Equal(objects, otherObjects) || *rng != *again {
		t.Fatal("unstable layout", err)
	}
}
