package storage

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"reflect"
	"testing"
)

func TestLoginProjection(t *testing.T) {
	k, l, b := fixture()
	b.Main[0], b.Main[8], b.Main[11] = value(1), value(10), value(1000)
	b.Pets[0][0], b.Pets[0][8] = value(3), value(1)
	b.Items[2][95], b.Items[3][95] = value(14), value(20)
	b.Items[0][13], b.Items[0][65], b.Items[0][18] = value(100), value(25), value(10)
	b.Skills[0][3] = value(7)
	s := Selected{Lock: Lock{Key: k}, Bundle: b, Limits: l}
	d := new(resource.Data)
	d.Skills = &resource.Skills{Jobs: []resource.Job{{}}, JobIndex: map[int32]int{0: 0}}
	d.Crafting = new(resource.Crafting)
	x, e := s.DecodeLogin()
	if e != nil {
		t.Fatal(e)
	}
	if e = x.Restore(d, nil); e != nil {
		t.Fatal(e)
	}
	if x.Bank[2] == nil || x.BankPets[2].Weight != 20 || x.Pets[1].Weight != 14 || x.Pets[1].Equipment[4] == nil || x.Skills[1].ID != 7 || x.Skills[0].ID != -1 || x.Status.Values != [7]int32{100, 30, 26, 21, 21, 97, 108} {
		t.Fatal(x.Status)
	}
	y, e := s.DecodeLogin()
	if e != nil || y.Restore(d, nil) != nil || x.Restore(d, nil) != nil || !reflect.DeepEqual(x, y) {
		t.Fatal("non-repeatable restore")
	}
	b.Items[0][3] = value(62)
	z, e := s.DecodeLogin()
	if e != nil || z.Restore(d, nil) == nil {
		t.Fatal("invalid equipment accepted", e)
	}
}

func TestItemTimerSnapshot(t *testing.T) {
	k, l, b := fixture()
	b.Items[0][68], b.Items[2][68] = value(2), value(2)
	s := Selected{Lock: Lock{Key: k}, Bundle: b, Limits: l}
	login, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	limits := &resource.Crafting{Limits: [][2]int32{{0, 10}}}
	login.Items[1].StartTimer(limits, 100)
	login.Pets[1].Equipment[4].StartTimer(limits, 101)
	snap, err := b.LoginSnapshot(k, login, login.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	data := snap.Copy()
	if data.Items[0][68] != value(1) || data.Items[0][69] != value(700) || data.Items[2][69] != value(701) || b.Items[0][68] != value(2) {
		t.Fatal("item timer snapshot")
	}
}
