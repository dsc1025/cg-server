package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strconv"
	"strings"
)

type upstream struct {
	events  eventLog
	id      session.ID
	ready   bool
	locked  func(string) bool
	unlock  func(session.ID, string) bool
	deliver func(session.ID, []string) bool
}

func (u *upstream) login(name, password string, number int32) []byte {
	return []byte("ACServerLogin " + protocol.Escape(name) + " " + protocol.Escape(password) + " " + protocol.Number(number) + " \n")
}
func (u *upstream) check(server, key string) []byte {
	return []byte("ACUCheckReq " + protocol.Escape(server) + " " + protocol.Escape(key) + " \n")
}
func (u *upstream) receive(id session.ID, line []byte) (outcome, []byte) {
	if id != u.id {
		return failed, nil
	}
	f := protocol.Fields(string(line), true)
	field := func(i int) string { return protocol.Unescape(protocol.Field(f, i)) }
	switch field(0) {
	case "ACServerLogin":
		u.ready = field(1) == "successful"
		if u.ready {
			u.events.print("[上游] 认证成功")
		} else {
			u.events.print("[警告] 上游认证失败")
		}
		return handled, nil
	case "ACUCheck":
		key := field(1)
		if u.locked != nil && u.locked(key) {
			return handled, nil
		}
		if len(key) >= 32 || u.unlock == nil || !u.unlock(id, key) {
			return failed, nil
		}
		return handled, nil
	case "Broadcast":
		db := "db_addressbook"
		switch field(3) {
		case "guild":
			db = "db_guild"
		case "online", "offline", "param", "chardelete":
		default:
			return handled, nil
		}
		key := field(1) + "#" + strconv.Itoa(int(protocol.Integer(field(2))))
		if len(key) >= 512 {
			return failed, nil
		}
		record := strings.NewReplacer("\n", "\\n", ",", "\\c", "|", "\\z", "\\", "\\y").Replace(key)
		return handled, []byte("DBGetEntryString " + db + " " + protocol.Escape(record) + " 0 0 \n")
	case "Message":
		if u.deliver != nil && u.deliver(id, f) {
			return handled, []byte("MessageAck " + protocol.Escape(field(3)) + " " + protocol.Number(protocol.Integer(field(4))) + " successful " + protocol.Number(protocol.Integer(field(8))) + " \n")
		}
		return failed, nil
	case "DBGetEntryString", "DBGetEntryRank", "DBGetEntryByCount", "DBUpdateEntryString", "DBDeleteEntryString", "DBUpdateEntryInt", "DBDeleteEntryInt", "DBGetEntryInt", "DBGetEntryByRank":
		if u.deliver != nil && !u.deliver(id, f) {
			return failed, nil
		}
		return handled, nil
	}
	return unmatched, nil
}
