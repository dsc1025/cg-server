package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strconv"
	"strings"
	"testing"
	"time"
)

func TestAddressBookExchange(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.setup.Numbers = map[string]int32{"servernumber": 7}
	s.cfg.messages = map[int32]string{1278: "empty", 1279: "no", 1280: "select\n", 1281: "both %s", 1283: "full", 1284: "target full", 1291: "add %s", 1292: "have %s", 1293: "added %s"}
	r := router{handlers: map[string]handler{"addressbook_exchange": s.receiveAddressBook, "addressbook_remove": s.receiveAddressBook, "party_window": s.receiveParty}}
	p, q, b := s.links[0], s.links[1], s.links[2]
	v, w, u := s.observer(p), s.observer(q), s.observer(b)
	v.login.State.Dir = 2
	move := func(peer *link, m *player, x int32) {
		peer.recipient.X, m.login.State.X = x, x
		if !s.world.Objects.Move(m.presence.Object, cell(peer)) {
			t.Fatal("move")
		}
	}
	send := func(peer *link, line string) string {
		t.Helper()
		status, reply := r.route(peer.entry, peer.owner, []byte(line), time.Unix(100, 0))
		if status != handled {
			t.Fatal(status, line)
		}
		return string(reply)
	}
	read := func(want string) {
		t.Helper()
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[1], buf); err != nil || string(buf) != want {
			t.Fatalf("got %q want %q %v", buf, want, err)
		}
	}
	reload := func(m *player) {
		t.Helper()
		m.bundle.Main[265] = storage.Cell{Text: string(m.lock.Key.Account), Valid: true}
		m.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
		m.login.Items = make([]*character.Item, 28)
		m.login.Bank = map[int]*character.Item{}
		m.login.Pets, m.login.BankPets = map[int]*character.Pet{}, map[int]*character.Pet{}
		snap, err := m.bundle.LoginSnapshot(m.lock.Key, &m.login, m.login.State, [5]int32{})
		if err != nil {
			t.Fatal(err)
		}
		selected := storage.Selected{Lock: m.lock, Bundle: snap.Copy(), Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
		l, err := selected.DecodeLogin()
		if err != nil {
			t.Fatal(err)
		}
		m.bundle, m.login = selected.Bundle, *l
	}
	request := Numbers("vcAz", 40, 30)
	if send(p, request) != textPacket("Zd", "empty") {
		t.Fatal("no target")
	}
	move(q, w, 41)
	if send(p, request) != textPacket("Zd", "no") {
		t.Fatal("closed")
	}
	move(b, u, 41)
	w.login.State.DataFlags1, u.login.State.DataFlags1 = 64, 64
	w.login.State.Name = "甲|乙"
	w.login.State.Level = 9
	w.login.State.FaceImageNumber = 99
	pick := func() string {
		t.Helper()
		if got := send(p, request); !strings.HasPrefix(got, "BZ ") || !p.entry.HasWindow(-1, 3) || len(v.cardTargets) != 2 {
			t.Fatal(got)
		}
		idx := int32(1)
		if v.cardTargets[0].id != q.entry.ID {
			idx = 2
		}
		return Numbers("xD", 40, 30, 3, -1, 0, idx)
	}
	choice := pick()
	move(q, w, 44)
	if send(p, choice) != "" || len(v.bundle.Contacts) != 0 {
		t.Fatal("stale")
	}
	move(q, w, 41)
	choice = pick()
	sound := Numbers("TFCu", 8)
	want := textPacket("Zd", "both 甲|乙") + textPacket("vI 0", "1|甲\\z乙||1|9|7|99|1|||") + sound
	if got := send(p, choice); got != want || send(p, choice) != "" {
		t.Fatalf("got %q want %q", got, want)
	}
	read(textPacket("Zd", "both a") + textPacket("vI 0", "1|a||1|0|7|0|1|||") + sound)
	move(b, u, 45)
	if send(p, request) != textPacket("Zd", "no") {
		t.Fatal("duplicate")
	}
	reload(v)
	reload(w)
	if v.bundle.AddressBook()[0].Key != w.lock.Key || w.bundle.AddressBook()[0].Key != v.lock.Key {
		t.Fatal("reload")
	}
	if out := send(p, Numbers("FPkR", 0)); out != textPacket("gnxd", strings.Repeat("|", 419))+textPacket("PhdQ", strings.Repeat("|", 119)) {
		t.Fatal(out)
	}
	if out := send(p, request); !strings.HasPrefix(out, textPacket("Zd", "add 甲|乙")) || len(w.bundle.Contacts) != 1 {
		t.Fatal(out)
	}
	read(textPacket("Zd", "added a") + sound)
	q.entry.Closing = true
	s.contactPresence(w, false)
	if !strings.Contains(s.addressBookPacket(v), "|9|0|99|") {
		t.Fatal("offline")
	}
	send(p, Numbers("FPkR", 0))
	reload(v)
	reload(w)
	if len(v.bundle.Contacts) != 0 || w.bundle.AddressBook()[0].Key != v.lock.Key {
		t.Fatal("offline remove")
	}
	q.entry.Closing = false
	old := w.bundle.AddressBook()[0]
	old.Key.Registration++
	w.bundle.SetContact(w.lock.Key, 0, old)
	if got := send(p, request); !strings.HasPrefix(got, textPacket("Zd", "both 甲|乙")) || w.bundle.AddressBook()[1].Key != v.lock.Key || w.bundle.AddressBook()[0] != old {
		t.Fatal("registration mismatch", got)
	}
	send(p, Numbers("FPkR", 0))
	move(b, u, 41)
	choice = pick()
	saved := w.bundle.Contacts
	w.bundle.Contacts = nil
	for i := 0; i < 60; i++ {
		w.bundle.SetContact(w.lock.Key, i, storage.Contact{Key: character.Key{Account: character.AccountID(strconv.Itoa(i)), Registration: 1}})
	}
	if got := send(p, choice); got != textPacket("Zd", "target full") || len(v.bundle.Contacts) != 0 {
		t.Fatal("target filled", got)
	}
	w.bundle.Contacts = saved
	move(b, u, 45)
	for i := 0; i < 60; i++ {
		v.bundle.SetContact(v.lock.Key, i, storage.Contact{Key: character.Key{Account: character.AccountID(strconv.Itoa(i)), Registration: 1}, Sequence: int32(i + 1)})
	}
	if send(p, request) != textPacket("Zd", "full") {
		t.Fatal("capacity")
	}
	send(p, Numbers("FPkR", 7))
	if got := send(p, request); !strings.Contains(got, "vI 7 ") || v.bundle.AddressBook()[7].Sequence != 61 {
		t.Fatal(got)
	}
}
