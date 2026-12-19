package app

import (
	"fmt"
	"slices"
)

func (c *gmCall) addressBook() string {
	s, v := c.s, c.v
	fill := c.name == "filladdressbook"
	if fill && c.args != "" {
		return c.fail("unexpected arguments")
	}
	type candidate struct {
		p *link
		t *player
	}
	peers := make([]candidate, 0, len(s.slots))
	for _, slot := range s.slots {
		p := s.links[slot]
		if t := s.observer(p); t != nil && t != v {
			peers = append(peers, candidate{p, t})
		}
	}
	slices.SortFunc(peers, func(a, b candidate) int { return a.t.presence.Actor.Number() - b.t.presence.Actor.Number() })
	book := v.bundle.AddressBook()
	written := 0
	for _, peer := range peers {
		t := peer.t
		free, seq, has := contactSlot(&book, t.lock.Key)
		if fill {
			book[written] = makeContact(t, seq)
			v.bundle.SetContact(v.lock.Key, written, book[written])
			written++
			if written == len(book) {
				break
			}
			continue
		}
		if free < 0 {
			break
		}
		if has {
			continue
		}
		other := t.bundle.AddressBook()
		if slot, _, exists := contactSlot(&other, v.lock.Key); slot < 0 || exists {
			continue
		}
		c.target += fmt.Sprintf(" contact=%d", t.presence.Actor.Number())
		out := s.exchangeCards(c.p, v, peer.p, t)
		if peer.p.entry.Closing {
			return out + c.fail("addressbook exchange incomplete")
		}
		return out + textPacket("Zd", "GM command completed.")
	}
	if !fill {
		c.target += " contact=-1"
		return c.fail("no eligible contact")
	}
	c.target += fmt.Sprintf(" cards=%d", written)
	var out string
	if written > 0 {
		out = s.addressBookPacket(v)
	}
	return out + textPacket("Zd", fmt.Sprintf("Address book updated: %d cards.", written))
}
