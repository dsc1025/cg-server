package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"slices"
	"strings"
)

func chatText(wire string) string {
	if len(wire) < 2 || !strings.ContainsRune("DPS", rune(wire[0])) {
		return ""
	}
	var b strings.Builder
	for i := 2; i < len(wire); i++ {
		if wire[i] != '\\' {
			b.WriteByte(wire[i])
			continue
		}
		i++
		if i == len(wire) {
			break
		}
		if n := strings.IndexByte("nczy", wire[i]); n >= 0 {
			b.WriteByte("\n,|\\"[n])
		}
	}
	return b.String()
}

func chatPacket(object int32, payload string, color, mode int32) string {
	return Numbers("zdr "+protocol.Number(object)+" "+protocol.Escape(payload), color, mode)
}

func (s *server) receiveChat(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	s.verifyWalk(p, v, n(1), n(2))
	raw := protocol.Unescape(protocol.Field(q.fields, 3))
	color, volume, mode := n(4), n(5), n(6)
	if uint32(color) > 9 || volume < 1 || volume > 5 || uint32(mode) > 2 || len(raw) == 0 || len(raw) > 256 {
		return handled, nil
	}
	a := &v.login.State
	a.ChatVolume = volume
	text := chatText(raw)
	if text == "" {
		return handled, nil
	}
	if len(text) >= 2 && text[0] == '[' && text[len(text)-1] == ']' {
		if reply, ok := s.gmCommand(p, v, q, text[1:len(text)-1]); ok {
			return handled, []byte(reply)
		}
	}
	if channel := s.cfg.primary.Integer("usechannel", 1); channel == 1 || channel < 0 {
		if len(text) > 1 && text[0] == '/' && strings.ContainsRune("JjNnWwGg", rune(text[1])) {
			return handled, nil
		}
		color = 0
	}
	party := s.partyIDs(p, v)
	group := len(party) > 1 && a.DataFlags1&0x20 != 0
	prefix := "P|"
	if group {
		prefix += "[GP]"
	}
	packet := chatPacket(int32(v.presence.Object.Number()), prefix+prepared(a.Name+": "+text, 255-len(prefix)), color, mode)
	quiet := strings.HasSuffix(text, "...")
	radius := volume
	if len(text) <= 2 && strings.HasSuffix(text, "!") {
		radius++
		if text == "!!" {
			radius++
		}
	}
	heard := false
	for _, slot := range s.slots {
		other := s.links[slot]
		t := s.observer(other)
		if t == nil || p == other || p.recipient.Scene != other.recipient.Scene {
			continue
		}
		member := slices.Contains(party, other.entry.ID)
		if group && !member || (!member || quiet) && (v.walk.battle || t.walk.battle) {
			continue
		}
		if quiet {
			if cell(other) != cell(p) && cell(other) != frontCell(p, v) {
				continue
			}
		} else if !member {
			dx, dy := t.login.State.X-a.X, t.login.State.Y-a.Y
			if dx < -radius || dx > radius || dy < -radius || dy > radius {
				continue
			}
		}
		s.sendSelection(other, []byte(packet))
		heard = true
	}
	if heard {
		a.TalkCount++
	}
	if !quiet {
		a.PopupNameColor = color
	}
	return handled, []byte(packet)
}
