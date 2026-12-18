package random

import "testing"

func TestStreams(t *testing.T) {
	s := New(5489)
	d := s.NewDungeon()
	if d.Floor.state != 3499211612%period+1 || s.Selection.Next() != 3890346734 {
		t.Fatal("selection consumption")
	}
	d.Floor.Between(1, 9)
	d.Shuffle.Shuffle([]int{1, 2, 3}, 4)
	if s.Battle.Between(9, 9) != 9 || s.Battle.next() != New(5489).Battle.next() {
		t.Fatal("shared stream")
	}
	x := New(0)
	if x.Battle.next() != 48271 || x.Battle.next() != 182605794 {
		t.Fatal("bad stream")
	}
}
