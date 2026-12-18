package resource

import "testing"

func TestMapScenes(t *testing.T) {
	a, _ := ParseMap(0, mapSample(true))
	b, _ := ParseMap(4, mapSample(false))
	b.ID = a.ID
	loc := Location{0, a.ID}
	alt := Location{4, b.ID}
	maps := Maps{loc: a, alt: b}
	f, ok := maps.Metadata(loc, 3, 4, 9)
	if !ok || f != [12]int32{0, 65537, 2, 1, 3, 4, 0, 0, 1, 8, -1, 9} {
		t.Fatal(f)
	}
	g, _ := maps.Metadata(alt, 0, 0, 0)
	if g[8] != 0 || g[9] != 0 {
		t.Fatal(g)
	}
	if v, ok := maps.Background(loc, 1, 3, DuelPolicy{}, nil); !ok || v != 258 {
		t.Fatal(v)
	}
	last := func(_, n int) int { return n }
	for _, tc := range []struct {
		l    Location
		c, v int
		want uint32
	}{
		{alt, 1, 2, 22143}, {alt, 1, 3, 22973}, {loc, 2, 3, 22979}, {Location{1, 1401}, 2, 3, 22978}, {Location{0, 33998}, 1, 3, 22971}, {Location{0, 33999}, 1, 3, 22973}, {alt, 8, 2, 18019}, {Location{1, 2}, 4, 3, 22973},
	} {
		if got, ok := maps.Background(tc.l, tc.c, tc.v, DuelPolicy{}, last); !ok || got != tc.want {
			t.Fatal(tc, got)
		}
	}
	if got, _ := maps.Background(loc, 1, 3, DuelPolicy{Option: -1}, nil); got != 22978 {
		t.Fatal(got)
	}
}
