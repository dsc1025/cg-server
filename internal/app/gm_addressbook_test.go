package app

import (
	"slices"
	"strings"
	"testing"
)

func TestGMFillAddressBook(t *testing.T) {
	s, v, send := gmFixture(t)
	if send("[filladdressbook x]") != textPacket("Zd", "GM command failed: unexpected arguments.") {
		t.Fatal("arguments")
	}
	slices.Reverse(s.slots)
	last := makeContact(s.observer(s.links[9]), 80)
	v.bundle.SetContact(v.lock.Key, 59, last)
	got := send("[filladdressbook]")
	book := v.bundle.AddressBook()
	if got != s.addressBookPacket(v)+textPacket("Zd", "Address book updated: 9 cards.") || book[59] != last {
		t.Fatal("refresh", got)
	}
	for i := 0; i < 9; i++ {
		peer := s.observer(s.links[i+1])
		if book[i].Key != peer.lock.Key || book[i].Sequence != int32(81+i) || len(peer.bundle.Contacts) != 0 {
			t.Fatal(i, book[i])
		}
	}
	s.slots = []int{0}
	if send("[filladdressbook]") != textPacket("Zd", "Address book updated: 0 cards.") || v.bundle.AddressBook() != book {
		t.Fatal("empty")
	}
}

func TestGMRandomAddressBook(t *testing.T) {
	s, v, send := gmFixture(t)
	s.slots = []int{3, 2, 1, 0}
	b, d := s.observer(s.links[1]), s.observer(s.links[3])
	b.bundle.SetContact(b.lock.Key, 0, makeContact(v, 1))
	v.bundle.SetContact(v.lock.Key, 0, makeContact(s.observer(s.links[2]), 1))
	s.cfg.messages[1281] = "new %s"
	got := send("[randomaddressbook]")
	if !strings.HasSuffix(got, Numbers("TFCu", 8)+textPacket("Zd", "GM command completed.")) || v.bundle.AddressBook()[1].Key != d.lock.Key || d.bundle.AddressBook()[0].Key != v.lock.Key {
		t.Fatal(got)
	}
	if send("[randomaddressbook]") != textPacket("Zd", "GM command failed: no eligible contact.") {
		t.Fatal("duplicate")
	}
}
