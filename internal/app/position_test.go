package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestPositionRecovery(t *testing.T) {
	m := &resource.Map{Width: 2, Height: 2}
	m.SetWalkable(1, 1, 1)
	d := new(resource.Data)
	d.Maps = resource.Maps{{Floor: 10}: m}
	d.Travel.Points = resource.LoginPoints{-1: {{0, 11, 2, 3}}}
	r := positionRules{d, 2, 60, 30, func(int, int) int { return 5 }}
	base := character.State{WhichType: 1, Floor: 10, X: 1, Y: 1, LastSaveTime: 100, DataFlags1: savedPosition | 1}
	r.logout(&base, 100, 90)
	if base.TimeOutServerNumber != 2 || base.DataFlags1>>16 != 1 {
		t.Fatal()
	}
	for i, want := range []int{1, 0, 2, 3, 4, 1, 4} {
		s := base
		now := uint32(160)
		switch i {
		case 1:
			now++
		case 2:
			s.TimeOutServerNumber++
		case 3:
			s.MapID = 1
			s.TimeOutDungeonID = 5
		case 4:
			s.DataFlags1 |= 5 << 16
		case 6:
			s.MapID = 3
			d.Maps[resource.Location{Group: 3, Floor: 10}] = m
		}
		v, e := r.resolve(&s, now, i == 5)
		if e != nil || v != want || s.DataFlags1&(savedPosition|1) != 0 || s.HP != 1 || want != 1 && s.Floor != 11 || i == 5 && s.Floor != 900 {
			t.Fatal(i, v, e)
		}
	}
	d.Travel.Points = nil
	s := base
	if _, e := r.resolve(&s, 161, false); e == nil || s.DataFlags1 != base.DataFlags1 {
		t.Fatal()
	}
}
