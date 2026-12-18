package resource

import "testing"

func TestTravelTables(t *testing.T) {
	var v Travel
	if v.ships("a\t1\nb\t2000") == nil || v.ships("a\t1\nb\t1\nc\t1001") != nil || v.Ships[1].Name != "b" {
		t.Fatal(v.Ships)
	}
	s := v.Ships[1]
	copy(s.Fields[19:], []int32{1, 2, 0, 2, 3, 4})
	if route := s.Route(); len(route) != 1 || route[0][0] != 2 {
		t.Fatal(route)
	}
	if v.harbors("x\t0") == nil || v.harbors("港\t1") != nil || v.Harbors[1].Name != "港" {
		t.Fatal(v.Harbors)
	}
	v.bosses("1\t1\t2\t3\t4\t5\t0\t0\ta\n1\t1\t2\t3\t4\t5\t0\t1\tb")
	b, ok := v.SelectBoss(1, nil)
	if !ok || b.Name != "b" || b.Argument(7) != "3|4|5|2|7" {
		t.Fatal(b)
	}
	if _, ok = v.SelectBoss(0, func(int, int) int { return 1 }); ok {
		t.Fatal("invalid random index")
	}
}
func TestLoginPoints(t *testing.T) {
	p, e := loginPoints([]byte("init: [[0, 1, 2, 3], [4, 5, 6, 7]]\n0: [[0, x, 9, 8]]\n1: [[1]]"))
	if e != nil {
		t.Fatal(e)
	}
	if a, ok := p.Select(false, 0, true, nil); !ok || a[1] != 1 {
		t.Fatal(a)
	}
	if a, ok := p.Select(true, 2, false, nil); !ok || a[1] != 1000 {
		t.Fatal(a)
	}
	if _, ok := p.Select(true, 1, false, nil); ok {
		t.Fatal("empty group")
	}
	if _, ok := p.Select(false, 1, false, func(int, int) int { return -1 }); ok {
		t.Fatal("invalid random")
	}
}
