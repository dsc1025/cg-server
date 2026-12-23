package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"time"
)

const (
	shortcutOK int32 = iota
	shortcutInvalid
	shortcutBusy
	shortcutFailed
	shortcutUnknown
)

type shortcutState struct {
	items   storage.Shortcuts
	pending [storage.ShortcutCount]bool
	stale   bool
	reading bool
}

func (s *server) shortcutPacket(v *player, slot, status int32) []byte {
	if v.shortcuts.stale && status != shortcutBusy {
		status = shortcutUnknown
	}
	values := []int32{slot, status}
	items := s.cfg.data.Items
	for _, id := range v.shortcuts.items {
		image := int32(-1)
		if items != nil && id >= 0 {
			if i, ok := items.Index[id]; ok && i >= 0 && i < len(items.Templates) {
				image = items.Templates[i].Fields[1]
			}
			for _, item := range v.login.Items {
				if item != nil && item.Fields[0] == id && item.Fields[63] == 0 {
					image = item.DisplayImage()
					break
				}
			}
		}
		values = append(values, id, image)
	}
	return []byte(Numbers("HKSync", values...))
}

func shortcutArgs(fields []string) (int32, int32, int32, bool) {
	if len(fields) == 5 && fields[4] == "" {
		fields = fields[:4]
	}
	if len(fields) != 4 {
		return -1, 0, 0, false
	}
	var args [3]int32
	for i, field := range fields[1:] {
		args[i] = protocol.Integer(field)
		if protocol.Number(args[i]) != field {
			return -1, 0, 0, false
		}
	}
	return args[0], args[1], args[2], true
}

func (s *server) canBindShortcut(v *player, item *character.Item, now int32) bool {
	if item.Fields[63] == 0 {
		return false
	}
	if item.Category() >= 0 {
		return !itemExpired(item, now) && item.Usable(&v.login, nil, s.cfg.data.Skills)
	}
	return fieldItemAvailable(item, now) && fieldUseFor(item.Text[7]).configured(item)
}

type shortcutRequest struct {
	slot, id   int32
	to, source int32
}

func (s *server) parseShortcut(v *player, q request) (shortcutRequest, bool) {
	req := shortcutRequest{slot: -1, id: -1, to: -1}
	if q.fields[0] == "HKGet" {
		return req, len(q.fields) == 1 || len(q.fields) == 2 && q.fields[1] == ""
	}
	slot, wire, id, ok := shortcutArgs(q.fields)
	if !ok || slot < 0 || slot >= storage.ShortcutCount {
		return req, false
	}
	req.slot, req.id = slot, id
	if q.fields[0] == "HKSwap" {
		if wire < 0 || wire >= storage.ShortcutCount || wire == slot || id < 0 {
			return req, false
		}
		req.to, req.source, req.id = wire, id, v.shortcuts.items[wire]
		return req, true
	}
	if wire == -1 && id == -1 {
		return req, true
	}
	index := int(wire) + 20*v.inventoryPage
	if wire < 8 || wire > 27 || id < 0 || index < 8 || index >= min(len(v.login.Items), int(v.login.State.ItemLimit)) {
		return req, false
	}
	item := v.login.Items[index]
	return req, item != nil && item.Fields[0] == id && s.canBindShortcut(v, item, int32(q.now.Unix()))
}

func (c *shortcutState) immediate(req shortcutRequest) (int32, bool) {
	if req.slot < 0 {
		if c.reading || c.pending != [storage.ShortcutCount]bool{} {
			return shortcutBusy, true
		}
		return shortcutOK, !c.stale
	}
	switch {
	case c.pending[req.slot] || req.to >= 0 && c.pending[req.to]:
		return shortcutBusy, true
	case c.stale:
		return shortcutUnknown, true
	case req.to >= 0 && c.items[req.slot] != req.source:
		return shortcutInvalid, true
	default:
		return shortcutOK, c.items[req.slot] == req.id
	}
}

func (c *shortcutState) setPending(req shortcutRequest, pending bool) {
	slot := req.slot
	if req.to >= 0 {
		c.pending[req.to] = pending
	}
	if slot < 0 {
		c.reading = pending
	} else {
		c.pending[slot] = pending
	}
}

type shortcutResult struct {
	status   int32
	snapshot *storage.Shortcuts
}

type shortcutSave func(context.Context, storage.Lock, int32, int32) error
type shortcutRead func(context.Context, storage.Lock) (storage.Shortcuts, error)

func (req shortcutRequest) execute(ctx context.Context, lock storage.Lock, save shortcutSave, read shortcutRead) (shortcutResult, error) {
	if req.slot >= 0 {
		writeCtx, cancel := context.WithTimeout(ctx, 5*time.Second)
		err := save(writeCtx, lock, req.slot, req.id)
		cancel()
		if !errors.Is(err, storage.ErrUncertain) {
			return shortcutResult{}, err
		}
	}
	// Read under the same character lock before deciding whether the write committed.
	readCtx, cancel := context.WithTimeout(ctx, 3*time.Second)
	defer cancel()
	items, err := read(readCtx, lock)
	if err != nil {
		return shortcutResult{status: shortcutUnknown}, nil
	}
	result := shortcutResult{snapshot: &items}
	if req.slot >= 0 && (items[req.slot] != req.id || req.to >= 0 && items[req.to] != req.source) {
		result.status = shortcutFailed
	}
	return result, nil
}

func (c *shortcutState) finish(req shortcutRequest, result shortcutResult, err error) int32 {
	c.setPending(req, false)
	switch {
	case err != nil:
		return shortcutFailed
	case result.snapshot != nil:
		c.items, c.stale = *result.snapshot, false
	case result.status == shortcutUnknown:
		c.stale = true
	case req.slot >= 0:
		c.items[req.slot] = req.id
		if req.to >= 0 {
			c.items[req.to] = req.source
		}
	}
	return result.status
}

func (s *server) shortcutHandler(save shortcutSave, read shortcutRead) handler {
	return func(q request) (outcome, []byte) {
		entry := q.entry
		p := s.links[entry.ID.Slot]
		v := s.observer(p)
		if v == nil || p.entry != entry {
			return handled, nil
		}
		req, ok := s.parseShortcut(v, q)
		if !ok {
			return handled, s.shortcutPacket(v, req.slot, shortcutInvalid)
		}
		if status, done := v.shortcuts.immediate(req); done {
			return handled, s.shortcutPacket(v, req.slot, status)
		}
		write := save
		if req.to >= 0 {
			write = func(ctx context.Context, lock storage.Lock, slot, id int32) error {
				return s.cfg.shortcut.SwapShortcuts(ctx, lock, slot, req.to, req.source, id)
			}
		}
		lock := v.lock
		var result shortcutResult
		j := orderedJob{kind: jobShortcut, key: lock.Key, work: func(ctx context.Context) error {
			var err error
			result, err = req.execute(ctx, lock, write, read)
			return err
		}, done: func(err error) {
			if s.saves.players[entry.ID] != v || s.links[entry.ID.Slot] != p || p.entry != entry || s.table.Find(entry.ID) != entry || entry.Closing || !entry.Owns(lock.Key) {
				return
			}
			status := v.shortcuts.finish(req, result, err)
			s.sendSelection(p, s.shortcutPacket(v, req.slot, status))
		}}
		if s.draining || s.saves.queue == nil || s.saves.queue.submit(j) == nil {
			return handled, s.shortcutPacket(v, req.slot, shortcutBusy)
		}
		v.shortcuts.setPending(req, true)
		return handled, nil
	}
}
