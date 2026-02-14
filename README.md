
This is a multi-threaded, non-blocking, `epoll` based fileserver that serves
files over HTTP 1.1. Worker threads are used to allow for parallelism and to
keep cores as saturated as possible with an IO bounded workload. This project
mainly exists for me to learn about `epoll` and also to serve as a baseline in
performance comparisons with `io_uring`.
