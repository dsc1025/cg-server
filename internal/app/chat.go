package app

import (
	"github.com/dsc1025/cg-server/internal/game"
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
	if a.OtherFlags&1 != 0 && strings.ContainsAny(text, "[]") {
		return handled, nil
	}
	if s.channelsEnabled() {
		if len(text) > 1 && text[0] == '/' {
			switch kind := text[1] & 0xdf; kind {
			case 'W':
				return handled, []byte(s.privateChat(v, raw, mode))
			case 'J', 'N', 'G':
				return s.channelChat(p, v, text, kind)
			}
		}
		color = 0
	}
	party := s.partyIDs(p, v)
	group := len(party) > 1 && a.DataFlags1&0x20 != 0
	prefix := "P|"
	if group {
		prefix += "[GP]"
	}
	makePacket := func() string {
		separator := ": "
		if s.itemRoll != nil && int32(s.itemRoll(1, 100)) <= a.SickLevel {
			separator = "#:#" + s.cfg.messages[1963+int32(s.itemRoll(0, 4))] + " "
		}
		return chatPacket(int32(v.presence.Object.Number()), prefix+prepared(a.Name+separator+text, 255-len(prefix)), color, mode)
	}
	packet := makePacket()
	force := a.OtherFlags&2 != 0
	quiet := !force && strings.HasSuffix(text, "...")
	radius := volume
	if len(text) <= 2 && strings.HasSuffix(text, "!") {
		radius++
		if text == "!!" {
			radius++
		}
	}
	if force {
		radius = 15
	}
	near := game.Audience{Scope: game.Nearby, Source: p.recipient, Radius: radius}
	battle := game.Audience{Scope: game.Battle, Source: p.recipient}
	idle := !v.walk.battle && a.OtherFlags&0x20 == 0
	heard := false
	for _, slot := range s.slots {
		other := s.links[slot]
		t := s.observer(other)
		if t == nil || p == other {
			continue
		}
		member := slices.Contains(party, other.entry.ID)
		if quiet || !member {
			sameBattle := v.walk.battle && t.walk.battle && battle.Includes(other.recipient)
			if quiet {
				if p.recipient.Scene != other.recipient.Scene || cell(other) != cell(p) && cell(other) != frontCell(p, v) {
					continue
				}
			} else if v.walk.battle && p.recipient.Battle >= 0 {
				if !sameBattle {
					continue
				}
			} else if !near.Includes(other.recipient) {
				continue
			}
			if !force {
				if group {
					if !member && t.login.State.BaseImageNumber != 0 {
						continue
					}
				} else if idle {
					if t.walk.battle || t.login.State.OtherFlags&0x20 != 0 {
						continue
					}
				} else if !sameBattle && t.login.State.BaseImageNumber != 0 {
					continue
				}
			}
		}
		s.sendSelection(other, []byte(makePacket()))
		heard = true
	}
	if heard {
		a.TalkCount++
	}
	if !quiet {
		a.PopupNameColor = color
	}
	if idle {
		packet += s.talkNPC(p, v, text, radius*2, quiet, q.now)
	}
	return handled, []byte(packet)
}
