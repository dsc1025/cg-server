package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"strings"
)

func (s *server) exchangeCards(p *link, v *player, peer *link, t *player) string {
	own, other := v.bundle.AddressBook(), t.bundle.AddressBook()
	a, aseq, ahas := contactSlot(&own, t.lock.Key)
	b, bseq, bhas := contactSlot(&other, v.lock.Key)
	if b < 0 {
		return textPacket("Zd", s.cfg.messages[1284])
	}
	if a < 0 {
		return textPacket("Zd", s.cfg.messages[1283])
	}
	message := func(id int32, name string) string { return textPacket("Zd", fmt.Sprintf(s.cfg.messages[id], name)) }
	var out, reply string
	if !ahas {
		c := makeContact(t, aseq)
		v.bundle.SetContact(v.lock.Key, a, c)
		id := int32(1281)
		if bhas {
			id = 1291
			reply = message(1293, v.login.State.Name)
		}
		out = message(id, c.Name) + s.contactPacket(a, c, t, 1)
	} else {
		out = message(1292, t.login.State.Name)
	}
	if !bhas {
		c := makeContact(v, bseq)
		t.bundle.SetContact(t.lock.Key, b, c)
		id := int32(1281)
		if ahas {
			id = 1291
		}
		reply = message(id, c.Name) + s.contactPacket(b, c, v, 1)
	}
	if dir := toward(p.recipient.X-peer.recipient.X, p.recipient.Y-peer.recipient.Y); dir >= 0 {
		t.login.State.Dir = int32(dir)
		act := func(q *link, m *player) {
			image := uint32(m.login.State.BaseBaseImageNumber)
			action := 31
			if image-100000 < 1000 || image-105000 < 1801 {
				action = 16
			}
			s.motion(q, m, action)
		}
		act(peer, t)
		act(p, v)
	}
	sound := Numbers("TFCu", 8)
	s.sendSelection(peer, []byte(reply+sound))
	return out + sound
}

func (s *server) receiveAddressBook(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	if q.fields[0] == "FPkR" {
		slot := n(1)
		if slot < 0 || slot >= 60 {
			return handled, nil
		}
		v.bundle.SetContact(v.lock.Key, int(slot), storage.Contact{})
		return handled, []byte(s.addressBookPacket(v))
	}
	s.verifyWalk(p, v, n(1), n(2))
	refs := v.cardTargets
	v.cardTargets = nil
	if q.fields[0] == "xD" {
		i, err := strconv.Atoi(protocol.Unescape(protocol.Field(q.fields, 6)))
		if err != nil || i < 1 || i > len(refs) || n(4) != -1 || v.walk.battle || v.login.State.OtherFlags&0x40 != 0 {
			return handled, nil
		}
		ref := refs[i-1]
		peer := s.links[ref.id.Slot]
		t := s.observer(peer)
		if t == nil || peer.entry.ID != ref.id || t.presence.Object != ref.object || t.walk.battle || t.login.State.DataFlags1&0x40 == 0 || peer.recipient.Scene != p.recipient.Scene {
			return handled, nil
		}
		dx, dy := p.recipient.X-peer.recipient.X, p.recipient.Y-peer.recipient.Y
		if dx < -1 || dx > 1 || dy < -1 || dy > 1 {
			return handled, nil
		}
		return handled, []byte(s.exchangeCards(p, v, peer, t))
	}
	if p.entry.HasWindow(-1, 3) {
		p.entry.CloseWindow()
	}
	book := v.bundle.AddressBook()
	if len(v.bundle.Contacts) >= 60 {
		if free, _, _ := contactSlot(&book, v.lock.Key); free < 0 {
			return handled, []byte(textPacket("Zd", s.cfg.messages[1283]))
		}
	}
	notice := int32(1278)
	var names strings.Builder
	names.WriteString(s.cfg.messages[1280])
	for i, h := range s.world.Objects.At(frontCell(p, v)) {
		if i == 20 || len(v.cardTargets) == 7 {
			break
		}
		for _, slot := range s.slots {
			peer := s.links[slot]
			t := s.observer(peer)
			if t == nil || t == v || t.presence.Object != h {
				continue
			}
			notice = 1279
			if t.walk.battle || t.login.State.OtherFlags&0x40 != 0 || t.login.State.DataFlags1&0x40 == 0 {
				break
			}
			other := t.bundle.AddressBook()
			free, _, bhas := contactSlot(&other, v.lock.Key)
			_, _, ahas := contactSlot(&book, t.lock.Key)
			if free < 0 || ahas && bhas {
				break
			}
			v.cardTargets = append(v.cardTargets, partyCandidate{peer.entry.ID, h})
			names.WriteString(t.login.State.Name + "\n")
			break
		}
	}
	switch len(v.cardTargets) {
	case 0:
		return handled, []byte(textPacket("Zd", s.cfg.messages[notice]))
	case 1:
		ref := v.cardTargets[0]
		v.cardTargets = nil
		return handled, []byte(s.exchangeCards(p, v, s.links[ref.id.Slot], s.saves.players[ref.id]))
	}
	if !p.entry.OpenWindow(-1, 3, 2, 0) {
		return failed, nil
	}
	return handled, []byte(strings.TrimSuffix(Numbers("BZ", 2, 2, 3, -1), "\n") + protocol.Escape(prepared(names.String(), 2047)) + " \n")
}
