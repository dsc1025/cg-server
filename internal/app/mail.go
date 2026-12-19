package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/record"
	"slices"
	"strconv"
	"strings"
	"time"
)

func mailPayload(at time.Time, text string, profile bool) string {
	at = at.Local()
	suffix := "-1"
	if profile {
		text = loginText(text, 511)
		suffix = ""
	}
	return loginText(fmt.Sprintf("%4d/%2d/%2d %2d:%02d|%s|%s", at.Year(), at.Month(), at.Day(), at.Hour(), at.Minute(), text, suffix), 2047)
}

func mailPacket(op string, slot int32, payload string, flags int32) string {
	return Numbers(op+" "+protocol.Number(slot)+" "+protocol.Escape(payload), flags)
}

func (s *server) mailNotice(id int32, name string) string {
	return textPacket("Zd", loginText(strings.ReplaceAll(s.cfg.messages[id], "%s", name), 255))
}

func (s *server) receiveProfileMail(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	parts := strings.SplitN(record.ProfileMail(protocol.Unescape(protocol.Field(q.fields, 1))), "|", 4)
	idx, err := strconv.ParseInt(parts[0], 10, 32)
	if err != nil || len(parts) < 2 {
		return handled, []byte(s.mailNotice(1318, ""))
	}
	peer, t := s.profilePlayer(int32(idx))
	if t == nil || t.login.State.Name != loginText(parts[1], 29) {
		return handled, []byte(s.mailNotice(1318, ""))
	}
	if !slices.Contains(v.profile.contacts[:], t.lock.Key) || v.lock.Key.Account != t.lock.Key.Account && !slices.Contains(t.profile.contacts[:], v.lock.Key) {
		return handled, []byte(s.mailNotice(1289, t.login.State.Name))
	}
	text := ""
	if len(parts) > 2 {
		text = parts[2]
	}
	packet := mailPacket("ow", s.world.ProfileIndex(v.presence), mailPayload(q.now, text, true), protocol.Integer(protocol.Field(q.fields, 2)))
	s.sendSelection(peer, []byte(packet))
	return handled, []byte(s.mailNotice(1322, t.login.State.Name))
}

func mailSenderIndex(v *player, key character.Key) int32 {
	for i, c := range v.bundle.AddressBook() {
		if c.Key == key && key.Account != "" {
			return int32(i)
		}
	}
	return -1
}

func (s *server) receiveMail(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	recipient := protocol.Integer(protocol.Field(q.fields, 1))
	flags := protocol.Integer(protocol.Field(q.fields, 3))
	payload := mailPayload(q.now, protocol.Unescape(protocol.Field(q.fields, 2)), false)
	if q.fields[0] == "uId" {
		return handled, []byte(s.guildMail(v, recipient, payload, flags))
	}
	group := recipient&0x400 != 0
	if !group && uint32(recipient) >= 60 {
		return handled, nil
	}
	var reply string
	delivered := false
	for i, c := range v.bundle.AddressBook() {
		if c.Key.Account == "" || !group && int32(i) != recipient {
			continue
		}
		peer, t := s.onlineCharacter(c.Key)
		if t == nil {
			if group && recipient&0x3ff != 0 {
				continue
			}
			if !s.queueMail(c.Key, pendingMail{sender: v.lock.Key, payload: payload, flags: flags}) {
				reply += s.mailNotice(1289, c.Name)
				continue
			}
			if group {
				continue
			}
		} else {
			index := mailSenderIndex(t, v.lock.Key)
			if index < 0 {
				if group {
					break
				}
				return handled, []byte(s.mailNotice(1296, t.login.State.Name))
			}
			s.sendSelection(peer, []byte(mailPacket("Mhbt", index, payload, flags)))
			if peer.entry.Closing && !s.queueMail(c.Key, pendingMail{sender: v.lock.Key, payload: payload, flags: flags}) {
				reply += s.mailNotice(1289, c.Name)
				continue
			}
		}
		delivered = true
		if !group {
			reply = s.mailNotice(1285, c.Name)
			break
		}
	}
	if delivered {
		v.login.State.SendMailCount++
		if group {
			reply += s.mailNotice(1287, "")
		}
	}
	return handled, []byte(reply)
}

func (s *server) guildMail(v *player, recipient int32, payload string, flags int32) string {
	g, from := s.membership(v)
	if from == nil || recipient < 0 {
		return ""
	}
	title := int32(-1)
	if recipient&0x400 != 0 {
		title = recipient & 255
	}
	var reply string
	sent := false
	for _, to := range g.Members {
		if to.Title < 0 || to.Title >= 32 || title >= 0 && title != to.Title || title < 0 && to.Sequence != recipient {
			continue
		}
		m := pendingMail{sender: from.Key, payload: payload, flags: flags & 255, guild: g, fromSeq: from.Sequence, toSeq: to.Sequence, title: title}
		p, t := s.onlineCharacter(to.Key)
		if t != nil {
			if !s.validGuildMail(t, m) {
				reply += s.mailNotice(1445, to.Name)
				continue
			}
			s.sendSelection(p, []byte(mailPacket("Rll", from.Sequence, payload, m.flags)))
		}
		if (t == nil || p.entry.Closing) && !s.queueMail(to.Key, m) {
			reply += s.mailNotice(1289, to.Name)
			continue
		}
		sent = true
		if title < 0 {
			reply += s.mailNotice(1448, to.Name)
			break
		}
	}
	if sent {
		v.login.State.SendMailCount++
		if title >= 0 {
			reply += s.mailNotice(1449, "")
		}
	}
	return reply
}

func (s *server) validGuildMail(v *player, m pendingMail) bool {
	g, to := s.membership(v)
	if g != m.guild || to == nil || to.Sequence != m.toSeq || m.title >= 0 && to.Title != m.title {
		return false
	}
	from := guildIdentity(g, m.sender)
	return from != nil && from.Title >= 0 && from.Title < 32 && from.Sequence == m.fromSeq
}
