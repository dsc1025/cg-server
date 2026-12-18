package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"strings"
)

func databaseKey(account string, registration int32) string {
	key := account + "#" + strconv.Itoa(int(registration))
	return protocol.Escape(strings.NewReplacer("\n", "\\n", ",", "\\c", "|", "\\z", "\\", "\\y").Replace(key))
}
func cleanupNotifications(k character.Key, serial int32, deleted bool) []byte {
	account := string(k.Account)
	suffix := databaseKey(account, k.Registration) + " " + protocol.Number(serial) + " 0 \n"
	packet := "DBDeleteEntryString db_addressbook " + suffix + "DBDeleteEntryInt db_duel " + suffix + "DBDeleteEntryInt db_gold " + suffix
	if deleted {
		packet += "Broadcast " + protocol.Escape(account) + " " + protocol.Number(k.Registration) + " chardelete 1 \n"
	}
	return []byte(packet)
}
func (s *server) notifyCleanup(k character.Key, serial int32, deleted bool) {
	u := s.upstream
	if u == nil {
		return
	}
	p := s.links[u.id.Slot]
	if p != nil && p.entry.ID == u.id && p.entry.Upstream && !p.peer.Queue(cleanupNotifications(k, serial, deleted)) {
		p.entry.Closing = true
	}
}
func (s *server) deleteCharacter(remove func(context.Context, character.Key) error) handler {
	return func(q request) (outcome, []byte) {
		e, id := q.entry, q.entry.ID
		p := s.links[id.Slot]
		fail := []byte("oy failed delete\\Sfailed \n")
		if p == nil || p.entry != e || s.table.Find(id) != e || p.login.cdkey == "" || s.table.Locked(p.login.cdkey) {
			return handled, fail
		}
		k := character.Key{Account: character.AccountID(p.login.cdkey), Registration: protocol.Integer(protocol.Field(q.fields, 1))}
		if !e.BeginDelete(k) {
			return handled, fail
		}
		j := orderedJob{kind: jobDELETE, key: k, work: func(ctx context.Context) error { return remove(ctx, k) }, done: func(err error) {
			if err == nil {
				s.cfg.events.print("[删除角色] 会话 %d，角色编号 %d，删除成功", id.Serial, k.Registration)
				s.notifyCleanup(k, id.Serial, true)
			} else {
				s.cfg.events.print("[删除角色] 会话 %d，角色编号 %d，失败，%s", id.Serial, k.Registration, businessError(err))
			}
			if s.links[id.Slot] != p || s.table.Find(id) != e || e.Closing || !s.table.Deleted(id) {
				return
			}
			reply := fail
			if err == nil {
				reply = []byte("oy successful  \n")
			} else if errors.Is(err, storage.ErrCharacterMissing) {
				reply = []byte("oy failed " + protocol.Escape(storage.ErrCharacterMissing.Error()) + " \n")
			}
			s.sendSelection(p, reply)
		}}
		if s.saves.queue.submit(j) == nil {
			s.cfg.events.print("[删除角色] 会话 %d，任务未入队", id.Serial)
			s.table.Deleted(id)
			return handled, fail
		}
		return handled, nil
	}
}
