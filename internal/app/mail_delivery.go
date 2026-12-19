package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/record"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"strings"
)

type pendingMail struct {
	sender                character.Key
	payload               string
	flags                 int32
	guild                 *storage.Guild
	fromSeq, toSeq, title int32
}

func (s *server) queueMail(to character.Key, m pendingMail) bool {
	if to.Account == "" || len(s.mailbox[to]) >= 60 || s.mailCount >= 8192 {
		return false
	}
	if s.mailbox == nil {
		s.mailbox = make(map[character.Key][]pendingMail)
	}
	s.mailbox[to] = append(s.mailbox[to], m)
	s.mailCount++
	return true
}

func systemMail(text string) string {
	var b strings.Builder
	for _, line := range strings.Split(text, "\\n") {
		if line != "" {
			b.WriteString(textPacket("Zd", line))
		}
	}
	return b.String()
}

func (s *server) deliverMail(p *link, v *player, m pendingMail) bool {
	if m.guild != nil {
		if s.validGuildMail(v, m) {
			s.sendSelection(p, []byte(mailPacket("Rll", m.fromSeq, m.payload, m.flags)))
			return !p.entry.Closing
		}
		notice := s.mailNotice(1445, v.login.State.Name)
		if peer, t := s.onlineCharacter(m.sender); t != nil {
			s.sendSelection(peer, []byte(notice))
		} else if notice != "" {
			s.queueMail(m.sender, pendingMail{payload: notice})
		}
		return true
	}
	if m.sender.Account == "" {
		if m.payload != "" {
			s.sendSelection(p, []byte(m.payload))
		}
	} else if slot := mailSenderIndex(v, m.sender); slot >= 0 {
		s.sendSelection(p, []byte(mailPacket("Mhbt", slot, m.payload, m.flags)))
	} else {
		notice := s.mailNotice(1296, v.login.State.Name)
		if peer, t := s.onlineCharacter(m.sender); t != nil {
			s.sendSelection(peer, []byte(notice))
			return !peer.entry.Closing
		}
		return s.queueMail(m.sender, pendingMail{payload: notice})
	}
	return !p.entry.Closing
}

func (s *server) flushMail(p *link) {
	v := s.observer(p)
	if v == nil || p.peer.Pending() > network.BufferSize/2 {
		return
	}
	queue := s.mailbox[p.owner]
	if len(queue) == 0 || !s.deliverMail(p, v, queue[0]) {
		return
	}
	queue[0] = pendingMail{}
	s.mailCount--
	if len(queue) == 1 {
		delete(s.mailbox, p.owner)
	} else {
		s.mailbox[p.owner] = queue[1:]
	}
}

func (s *server) receiveMailMessage(id session.ID, f []string) bool {
	if s.upstream == nil || id != s.upstream.id || len(f) == 0 {
		return false
	}
	if f[0] != "Message" {
		return true
	}
	if len(f) < 9 {
		return false
	}
	key := func(i int) character.Key {
		return character.Key{Account: character.AccountID(protocol.Unescape(f[i])), Registration: protocol.Integer(f[i+1])}
	}
	from, to := key(1), key(3)
	payload, flags := protocol.Unescape(f[5]), protocol.Integer(f[6])
	if len(payload) >= 2048 {
		return false
	}
	if from.Account == "" || from.Account == "system" {
		p, t := s.onlineCharacter(to)
		if t != nil {
			return s.deliverMail(p, t, pendingMail{payload: systemMail(payload)})
		}
		return from.Account == ""
	}
	if flags&0x100 != 0 {
		var guild int64
		if to.Account == "GrpMsg" {
			account, number, ok := strings.Cut(record.ProfileMail(string(from.Account)), "#")
			if !ok {
				return false
			}
			var err error
			guild, err = strconv.ParseInt(number, 10, 32)
			if err != nil || guild <= 0 {
				return false
			}
			from.Account = character.AccountID(account)
		}
		if to.Account != "GrpMsg" {
			p, t := s.onlineCharacter(to)
			if t == nil {
				return false
			}
			g, m := s.membership(t)
			if m == nil {
				return false
			}
			sender := guildIdentity(g, from)
			if sender == nil || sender.Title < 0 || sender.Title >= 32 {
				return false
			}
			s.sendSelection(p, []byte(mailPacket("Rll", sender.Sequence, payload, flags&255)))
			return !p.entry.Closing
		}
		g := s.guilds[int32(guild)]
		sender := guildIdentity(g, from)
		if sender == nil || sender.Title < 0 || sender.Title >= 32 || to.Registration < 0 || to.Registration >= 32 {
			return false
		}
		packet := mailPacket("Rll", sender.Sequence, payload, flags&255)
		for _, member := range g.Members {
			if member.Title != to.Registration {
				continue
			}
			p, t := s.onlineCharacter(member.Key)
			if t == nil {
				continue
			}
			if current, m := s.membership(t); current == g && m != nil {
				s.sendSelection(p, []byte(packet))
			}
		}
		return true
	}
	if to.Account == "GrpMsg" {
		for _, slot := range s.slots {
			p := s.links[slot]
			if t := s.observer(p); t != nil {
				if i := mailSenderIndex(t, from); i >= 0 {
					s.sendSelection(p, []byte(mailPacket("Mhbt", i, payload, flags)))
				}
			}
		}
		return true
	}
	p, t := s.onlineCharacter(to)
	return t != nil && s.deliverMail(p, t, pendingMail{sender: from, payload: payload, flags: flags})
}
