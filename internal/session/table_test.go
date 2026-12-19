package session

import "testing"

func TestCapacity(t *testing.T) {
	tab := NewTable(6, "extra", 1)
	a := tab.Attach("a", 1, false)
	if a.ID == (ID{}) || a.ID.Serial != 0 || tab.Find(ID{}) != nil {
		t.Fatal("first session must be distinct from an empty ID")
	}
	b := tab.Attach("b", 1, false)
	if a.Busy || !b.Busy || tab.Attach("c", 1, false) != nil || tab.Count() != 2 {
		t.Fatal("reserve")
	}
	for range 4 {
		if tab.Attach("extra", 1, false) == nil {
			t.Fatal("extra")
		}
	}
	if tab.Attach("extra", 1, false) != nil || !tab.Release(a.ID) || tab.Release(a.ID) || tab.Count() != 5 {
		t.Fatal("full")
	}
	u := tab.Attach("u", 1, true)
	if u.Expired(200) || b.Expired(121) || !b.Expired(122) || !b.Reject() || b.Reject() || tab.Find(a.ID) != nil {
		t.Fatal("limits")
	}
	f := uint32(1)
	b.MarkDrop(&f)
	if f != 513 {
		t.Fatal(f)
	}
}
