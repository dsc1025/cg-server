package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
)

func (s *server) onlineCharacter(key character.Key) (*link, *player) {
	h := s.world.PresenceByKey(key)
	if h == nil {
		return nil, nil
	}
	a, ok := s.world.Player(h.Actor)
	if !ok {
		return nil, nil
	}
	p := s.links[a.Session.Slot]
	v := s.observer(p)
	if v == nil || v.presence != h || v.lock.Key != key {
		return nil, nil
	}
	return p, v
}

func contactSlot(book *[60]storage.Contact, key character.Key) (free int, seq int32, has bool) {
	free = -1
	for i := range book {
		c := &book[i]
		if c.Key.Account == "" {
			if free < 0 {
				free = i
			}
			continue
		}
		seq = max(seq, c.Sequence)
		has = has || c.Key == key
	}
	return free, seq + 1, has
}

func makeContact(t *player, seq int32) storage.Contact {
	a := &t.login.State
	return storage.Contact{Key: t.lock.Key, Level: a.Level, Image: a.FaceImageNumber, Sequence: seq, Guild: a.GuildID, Title: a.TitleID, Name: a.Name, OwnTitle: a.OwnTitle}
}

func (s *server) contactRecord(c storage.Contact, t *player) (string, string) {
	if c.Key.Account == "" {
		return "|||||||", ""
	}
	var online int32
	var guild string
	if t != nil {
		online = s.cfg.setup.Numbers["servernumber"]
		if c.Guild >= 0 && c.Guild == t.login.State.GuildID && t.login.State.TitleID != -1 {
			guild = prepared(t.guildName, 63)
		}
	} else if g := s.guilds[c.Guild]; g != nil {
		if m := guildIdentity(g, c.Key); m != nil && m.Title >= 0 {
			guild = prepared(g.Name, 63)
		}
	}
	return fmt.Sprintf("1|%s|%s|%d|%d|%d|%d|", prepared(c.Name, 63), c.OwnTitle, c.Sequence, c.Level, online, c.Image), guild
}

func (s *server) contactPacket(slot int, c storage.Contact, t *player, update int) string {
	record, guild := s.contactRecord(c, t)
	if guild == "" {
		guild = "|"
	}
	return textPacket("vI "+protocol.Number(int32(slot)), loginText(fmt.Sprintf("%s%d|%s|", record, update, guild), 127))
}

func (s *server) addressBookPacket(v *player) string {
	var book, guilds strings.Builder
	for slot, c := range v.bundle.AddressBook() {
		var t *player
		if c.Key.Account != "" {
			_, t = s.onlineCharacter(c.Key)
			if t != nil {
				fresh := makeContact(t, c.Sequence)
				fresh.Name = c.Name
				if fresh != c {
					c = fresh
					v.bundle.SetContact(v.lock.Key, slot, c)
				}
			}
		}
		row, guild := s.contactRecord(c, t)
		if book.Len()+len(row) > 7678 {
			break
		}
		book.WriteString(row)
		guilds.WriteString(guild + "||")
	}
	return textPacket("gnxd", strings.TrimSuffix(book.String(), "|")) + textPacket("PhdQ", strings.TrimSuffix(guilds.String(), "|"))
}

func (s *server) contactPresence(v *player, online bool) {
	for _, slot := range s.slots {
		p := s.links[slot]
		other := s.observer(p)
		if other == nil || other == v || len(other.bundle.Contacts) == 0 {
			continue
		}
		for i, c := range other.bundle.AddressBook() {
			if c.Key != v.lock.Key {
				continue
			}
			var t *player
			if online {
				t = v
				name := c.Name
				c = makeContact(v, c.Sequence)
				c.Name = name
				other.bundle.SetContact(other.lock.Key, i, c)
			}
			s.sendSelection(p, []byte(s.contactPacket(i, c, t, 0)))
		}
	}
}
