package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) receivePosition(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	a := &v.login.State
	if a.Position == 0 {
		a.Position = 1
	} else {
		a.Position = 0
	}
	return handled, []byte(Numbers("Ov", a.Position))
}

func (s *server) receiveTitle(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.login.State.DataFlags1&1 != 0 {
		return handled, nil
	}
	l := &v.login
	a := &l.State
	before, titles := *a, l.Titles
	field := protocol.Field(q.fields, 1)
	op := q.fields[0]
	refresh := op != "tj"
	var out string
	if op == "ACwB" {
		a.OwnTitle = loginText(protocol.Unescape(field), 31)
		out = textPacket("aPc", protocol.Number(0x40000000)+"|"+a.OwnTitle+"|")
	} else {
		slot := protocol.Integer(field)
		if slot < -1 || slot >= 48 || slot == -1 && op == "tj" {
			return handled, nil
		}
		valid := slot == -1
		if slot >= 0 {
			id := l.Titles[slot].ID
			_, found := s.cfg.data.Growth.Titles[id]
			valid = id >= 0 && found
		}
		if op == "tj" {
			if !valid {
				return handled, nil
			}
			l.SetTitleSlot(int(slot), character.Title{ID: -1, Maker: -1})
			if a.IndexOfEqTitle == slot {
				a.IndexOfEqTitle = -1
				refresh = true
			}
		} else if valid {
			a.IndexOfEqTitle = slot
		}
		packet, err := titlePacket(l, s.cfg.data)
		if err != nil {
			*a, l.Titles = before, titles
			return failed, nil
		}
		out = packet + maskedNumbers("aPc", 0x10000000, a.IndexOfEqTitle)
	}
	if refresh {
		record, err := s.playerRecord(v)
		if err != nil {
			*a, l.Titles = before, titles
			return failed, nil
		}
		notice := textPacket("nsY", record)
		s.viewers(p.recipient, false, func(other *link, _ *player) {
			if other != p {
				s.sendSelection(other, []byte(notice))
			}
		})
		if op == "zGp" {
			out += notice
		} else {
			out = notice + out
		}
	}
	return handled, []byte(out)
}
