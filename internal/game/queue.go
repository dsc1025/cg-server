package game

import "errors"

const CompletionBudget = 100

// Mailbox isolates each connection. A successful enqueue transfers the buffer.
type Mailbox struct {
	Input  *Queue[[]byte]
	Output *Queue[[]byte]
}

func NewMailbox(inbound, outbound, writeBudget int) (*Mailbox, error) {
	input, err := NewQueue[[]byte](inbound, 1)
	if err != nil {
		return nil, err
	}
	output, err := NewQueue[[]byte](outbound, writeBudget)
	if err != nil {
		return nil, err
	}
	return &Mailbox{Input: input, Output: output}, nil
}

type Queue[T any] struct {
	items  chan T
	budget int
}

func NewQueue[T any](capacity, budget int) (*Queue[T], error) {
	if capacity <= 0 || budget <= 0 {
		return nil, errors.New("queue capacity and budget must be positive")
	}
	return &Queue[T]{items: make(chan T, capacity), budget: budget}, nil
}

// TryPush transfers ownership only on success. Producers stop via cancellation.
func (q *Queue[T]) TryPush(value T) bool {
	select {
	case q.items <- value:
		return true
	default:
		return false
	}
}

// Consume takes only the batch present at the start of this round. One consumer per queue.
func (q *Queue[T]) Consume(apply func(T)) int {
	n := min(len(q.items), q.budget)
	for range n {
		apply(<-q.items)
	}
	return n
}
