package resource

import "sync/atomic"

// Catalog publishes a complete generation. Readers retain their generation
// until they release their own reference, including across a reload.
type Catalog struct{ current atomic.Pointer[Data] }

func (c *Catalog) Current() *Data { return c.current.Load() }
func (c *Catalog) Reload(s Sources) error {
	next, err := Load(s)
	if err != nil {
		return err
	}
	c.current.Store(next)
	return nil
}
func (c *Catalog) Close() { c.current.Store(nil) }
