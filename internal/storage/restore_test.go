package storage

import (
	"reflect"
	"slices"
	"testing"
)

type placements struct {
	objects []Placement
	fail    int
}

func (p *placements) Place(v Placement) (int, error) {
	if len(p.objects) == p.fail {
		return -1, ErrConflict
	}
	p.objects = append(p.objects, v)
	return len(p.objects), nil
}
func (p *placements) Release(pet bool, id int) { p.objects = p.objects[:id-1] }
func TestRestoreHouse(t *testing.T) {
	k, l, b := fixture()
	item, pet, eq := slices.Clone(b.Items[0]), slices.Clone(b.Pets[0]), slices.Clone(b.Items[2])
	item[90], item[93], item[75], item[76] = value(2), value(19), value(14), value(15)
	pet[98], pet[101], pet[56], pet[71], pet[72] = value(2), value(4), value(0), value(16), value(17)
	eq[90], eq[93] = value(40), value(4042)
	b.Items = append(b.Items, item, eq)
	b.Pets = append(b.Pets, pet)
	p := &probe{script: &script{data: b}}
	db, e := openPool(t.Context(), p)
	if e != nil {
		t.Fatal(e)
	}
	defer db.Close()
	x, e := db.LoadBundle(t.Context(), k, l)
	if e != nil {
		t.Fatal(e)
	}
	pool := &placements{fail: 1}
	if _, e = x.RestoreHouse(k, l, 9, pool); e == nil || len(pool.objects) != 0 || !reflect.DeepEqual(x, b) {
		t.Fatal("rollback")
	}
	bad := x.clone()
	bad.Items = append(bad.Items, item)
	if _, e = bad.RestoreHouse(k, l, 9, pool); e == nil || len(pool.objects) != 0 {
		t.Fatal("duplicate")
	}
	pool.fail = -1
	got, e := x.RestoreHouse(k, l, 9, pool)
	if e != nil || len(got) != 2 || pool.objects[0].X != 14 || pool.objects[1].Y != 17 || pool.objects[1].Row[4] != value(9) || !reflect.DeepEqual(pool.objects[1].Equipment[2], eq) {
		t.Fatal(got, e)
	}
	_, _, want := fixture()
	if !reflect.DeepEqual(x, want) {
		t.Fatal("lost retained rows")
	}
}
