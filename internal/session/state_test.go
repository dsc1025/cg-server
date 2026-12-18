package session

import "testing"

func TestOwnership(t *testing.T) {
	tab := NewTable(8, "", 1)
	e := tab.Attach("a", 0, false)
	if e.Select(0) || !e.BeginAuth("user") || !tab.Authenticated(e.ID, true) || !e.List() || e.Select(1) || !tab.Listed(e.ID) || !e.Select(1) {
		t.Fatal("phase")
	}
	k := e.Owner()
	other := k
	other.Registration++
	if tab.Loaded(e.ID, other, true) || e.Owns(k) || !tab.Loaded(e.ID, k, true) || !e.Owns(k) {
		t.Fatal("owner")
	}
	if !tab.Disconnect(e.ID, true) || tab.Disconnect(e.ID, false) || tab.Saved(e.ID, k, false) || tab.Count() != 1 || !tab.Saved(e.ID, k, true) {
		t.Fatal("pending save")
	}
	next := tab.Attach("b", 1, false)
	if next.ID.Slot != e.ID.Slot || tab.Saved(e.ID, k, true) || tab.Loaded(e.ID, k, true) || next.Phase() != Connected {
		t.Fatal("stale")
	}
}
