package resource

import (
	"strings"
	"testing"
	"time"
)

func TestAuxiliary(t *testing.T) {
	src := &Map{Width: 2, Height: 1, Tiles: []uint16{1, 2}, Objects: []uint16{3, 4}}
	d := Data{Maps: Maps{{0, 7}: src}, files: map[string][]byte{
		"houseroomfile": []byte("1\t0\t7\t0\t0\t0\t0\t1\t0"),
		"warpfile":      []byte("w\t7\t0\t0\t8\t3\t4"),
		"techareafile":  []byte("name\t1\t3\t0\t0\t0\t7\t9\t2\t0\t0\t1" + strings.Repeat("\t", 22)),
		"effectfile":    []byte("0\t7\t3\t1\t*\t*\t*\t*\t*\n0\t7\t1\t0\t*\t*\t*\t0\t60"),
	}}
	if e := d.loadAux(Sources{}); e != nil {
		t.Fatal(e)
	}
	a, b := d.Maps[Location{3, 1}], d.Maps[Location{3, 10}]
	a.Objects[0] = 0
	a.Tiles[0] = 0
	if b.Objects[0] != 3 || b.Tiles[0] != 1 || b.Tiles[1] != 0x735 || src.Tiles[1] != 2 {
		t.Fatal("shared house")
	}
	p := Point{Location{0, 7}, 0, 0}
	if dst, ok := d.Exit(p); !ok || dst.Floor != 8 || dst.X != 3 {
		t.Fatal(dst)
	}
	if ids, best := d.Matches(p, 3); len(ids) != 1 || best != 0 {
		t.Fatal(ids, best)
	}
	now := time.Date(2026, 1, 1, 1, 0, 0, 0, time.UTC)
	for sec, want := range map[int]uint32{0: 3, 1: 2, 60: 3} {
		if d.Mask(p.Location, now.Add(time.Duration(sec)*time.Second)) != want {
			t.Fatal(sec)
		}
	}
}
