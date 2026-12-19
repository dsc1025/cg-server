package resource

import (
	"slices"
	"testing"

	"github.com/dsc1025/cg-server/internal/random"
)

func TestDungeonStairProbe(t *testing.T) {
	m := &Map{Width: 24, Height: 24, Tiles: make([]uint16, 576), Objects: make([]uint16, 576)}
	for i := range m.Tiles {
		m.Tiles[i] = 1
	}
	streams := random.New(12344)
	d := dungeonPositions{m: m, tiles: Tiles{0: {2: 1}, 1: {2: 1}}, rng: &random.Dungeon{Floor: streams.Battle, Shuffle: streams.Selection}}
	l := &dungeonLayout{rooms: []DungeonRoom{{4, 4, 14, 14}}}
	if !d.place(l, false) || !d.place(l, true) || !slices.Equal(d.occupied, [][2]int{{9, 12}, {12, 14}, {10, 13}}) {
		t.Fatal(d.occupied)
	}
	for range 6 {
		streams.Battle.Between(0, 99)
	}
	if streams.Battle != d.rng.Floor {
		t.Fatal("random count")
	}
	for y := range 24 {
		m.Objects[y*24+11] = 2
	}
	if d.connected(d.occupied[0], d.occupied[1]) {
		t.Fatal("closed barrier")
	}
	m.Objects[3*24+11] = 0
	if !d.connected(d.occupied[0], d.occupied[1]) {
		t.Fatal("detour")
	}
	m.Objects[10*24+8] = 2
	if off := d.offset(9, 9); off != -1 {
		t.Fatal("blocked clearance", off)
	}
	m.Objects[7*24+11] = 0
	if off := d.offset(9, 9); off != 3 {
		t.Fatal("diagonal clearance", off)
	}
	for i := range m.Objects {
		m.Objects[i] = 2
	}
	m.Objects[11*24+11] = 0
	if !d.place(l, true) || d.occupied[3] != [2]int{11, 11} {
		t.Fatal("special center", d.occupied)
	}
	if d.place(l, true) {
		t.Fatal("occupied center")
	}
}
