package character

import "github.com/dsc1025/cg-server/internal/random"

type twister struct{ stream random.MT }

func (t *twister) seed(seed uint32) { t.stream.Seed(seed) }
func (t *twister) next() uint32     { return t.stream.Next() }
