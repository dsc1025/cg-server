package resource

import (
	"os"
	"testing"
)

func TestTiles(t *testing.T) {
	tiles := ParseTiles("0\n1 0 0 0\n1  1  1  1 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19\n2 1 1 0\n3 1 1 2\n20000\n220001\n265535\n")
	if len(tiles) != 5 || tiles[20001][2] != 1 || tiles[1][18] != 19 {
		t.Fatal(tiles)
	}
	m := Map{Width: 2, Height: 2, Tiles: []uint16{1, 1, 0, 1}, Objects: []uint16{0, 2, 3, 0}}
	if !m.ValidateTiles(tiles) || m.Step(tiles, 0, 0, 3) || !m.Walkable(tiles, 0, 1, -1) || m.Walkable(tiles, 2, 0, 1) {
		t.Fatal("boundary")
	}
	if !m.SetWalkable(1, 0, 1) || !m.Step(tiles, 0, 0, 3) || m.Information(1, 0, 257) != 1 || m.Information(0, 0, 1) != 0xc101 {
		t.Fatal("override")
	}
	m.SetWalkable(1, 0, 0)
	if m.Step(tiles, 0, 0, 3) {
		t.Fatal("clear")
	}
	m.SetWalkable(2, 0, -1)
	if m.Walkable(tiles, 0, 1, -1) || !m.Walkable(tiles, 0, 1, 1) {
		t.Fatal("linear edge")
	}
	if v, ok := m.DuelScene(tiles, 0, 0, func(a, b int) int { return b }); !ok || v != 11 {
		t.Fatal(v)
	}
	ext, _ := ParseMap(0, mapSample(true))
	if ext.Walkable(nil, 0, 0, -1) || !ext.Walkable(nil, 1, 0, -1) {
		t.Fatal("collision")
	}
	b, e := os.ReadFile("../../data/map/newmapset.txt")
	if e != nil || ParseTiles(string(b))[1][2] != 1 {
		t.Fatal(e)
	}
}
