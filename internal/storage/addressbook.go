package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
)

type Contact struct {
	Key                                  character.Key
	Level, Image, Sequence, Guild, Title int32
	Name, OwnTitle                       string
}

func (b Bundle) AddressBook() [60]Contact {
	var book [60]Contact
	for _, row := range b.Contacts {
		if len(row) != 12 {
			continue
		}
		slot, err := number(row[2])
		if err != nil || slot < 0 || slot >= len(book) {
			continue
		}
		reg, err := number(row[6])
		if err != nil || !row[7].Valid {
			continue
		}
		n := func(i int) int32 { x, _ := number(row[i]); return int32(x) }
		book[slot] = Contact{Key: character.Key{Account: character.AccountID(row[7].Text), Registration: int32(reg)}, Level: n(3), Image: n(4), Sequence: n(5), Guild: n(10), Title: n(11), Name: row[8].Text, OwnTitle: row[9].Text}
	}
	return book
}

func (b *Bundle) SetContact(owner character.Key, slot int, c Contact) {
	if slot < 0 || slot >= 60 {
		return
	}
	pos := len(b.Contacts)
	for i, row := range b.Contacts {
		if len(row) == 12 {
			if n, err := number(row[2]); err == nil && n == slot {
				pos = i
				break
			}
		}
	}
	if c.Key.Account == "" {
		if pos < len(b.Contacts) {
			b.Contacts = slices.Delete(b.Contacts, pos, pos+1)
		}
		return
	}
	row := []Cell{{string(owner.Account), true}, intCell(owner.Registration), intCell(int32(slot)), intCell(c.Level), intCell(c.Image), intCell(c.Sequence), intCell(c.Key.Registration), {string(c.Key.Account), true}, {c.Name, true}, {c.OwnTitle, true}, intCell(c.Guild), intCell(c.Title)}
	if pos == len(b.Contacts) {
		b.Contacts = append(b.Contacts, row)
	} else {
		b.Contacts[pos] = row
	}
}
