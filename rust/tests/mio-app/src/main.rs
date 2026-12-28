use mio::net::{TcpListener, TcpStream, UdpSocket};
use mio::unix::pipe;
use mio::{Events, Interest, Poll, Token, Waker};
use std::io::{Read, Write};
use std::net::SocketAddr;
use std::time::Duration;

const CLIENT: Token = Token(1);
const SERVER: Token = Token(2);
const WAKE: Token = Token(3);
const PIPE_RECV: Token = Token(4);
const PIPE_SEND: Token = Token(5);
const UDP_A: Token = Token(6);
const UDP_B: Token = Token(7);
const LISTENER: Token = Token(8);

fn wait_for<F>(
    poll: &mut Poll,
    events: &mut Events,
    label: &str,
    mut matches: F,
) -> Result<(), Box<dyn std::error::Error>>
where
    F: FnMut(&mio::event::Event) -> bool,
{
    for _ in 0..5 {
        poll.poll(events, Some(Duration::from_secs(1)))?;
        for event in events.iter() {
            if matches(event) {
                return Ok(());
            }
        }
    }
    Err(format!("timeout waiting for {label}").into())
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut poll = Poll::new()?;
    let mut events = Events::with_capacity(16);
    println!("poll_new_ok");

    let waker = Waker::new(poll.registry(), WAKE)?;
    waker.wake()?;
    wait_for(&mut poll, &mut events, "waker readable event", |event| {
        event.token() == WAKE && event.is_readable()
    })?;
    println!("waker_event_ok");

    let (mut pipe_sender, mut pipe_receiver) = pipe::new()?;
    println!("pipe_new_ok");
    poll.registry().register(&mut pipe_sender, PIPE_SEND, Interest::WRITABLE)?;
    poll.registry().register(&mut pipe_receiver, PIPE_RECV, Interest::READABLE)?;
    wait_for(&mut poll, &mut events, "pipe sender writable event", |event| {
        event.token() == PIPE_SEND && event.is_writable()
    })?;
    println!("pipe_writable_event_ok");
    pipe_receiver.set_nonblocking(false)?;
    pipe_receiver.set_nonblocking(true)?;
    println!("pipe_set_nonblocking_ok");
    let empty_read = pipe_receiver.try_io(|| {
        let mut byte = [0u8; 1];
        (&pipe_receiver).read(&mut byte)
    });
    match empty_read {
        Err(ref err) if err.kind() == std::io::ErrorKind::WouldBlock => {
            println!("pipe_try_io_wouldblock_ok");
        }
        other => return Err(format!("empty nonblocking pipe read: {other:?}").into()),
    }

    pipe_sender.write_all(b"pipe")?;
    println!("pipe_write_ok");
    wait_for(&mut poll, &mut events, "pipe receiver readable event", |event| {
        event.token() == PIPE_RECV && event.is_readable()
    })?;
    println!("pipe_readable_event_ok");
    let mut pipe_buf = [0u8; 4];
    pipe_receiver.read_exact(&mut pipe_buf)?;
    if &pipe_buf != b"pipe" {
        return Err(format!("pipe received unexpected bytes: {pipe_buf:?}").into());
    }
    println!("pipe_read_ok");
    poll.registry().deregister(&mut pipe_sender)?;
    poll.registry().deregister(&mut pipe_receiver)?;

    let mut udp_a = UdpSocket::bind("127.0.0.1:0".parse()?)?;
    let mut udp_b = UdpSocket::bind("127.0.0.1:0".parse()?)?;
    let udp_b_addr = udp_b.local_addr()?;
    let udp_b_target: SocketAddr = format!("127.0.0.1:{}", udp_b_addr.port()).parse()?;
    poll.registry().register(
        &mut udp_a,
        UDP_A,
        Interest::READABLE | Interest::WRITABLE,
    )?;
    poll.registry().register(
        &mut udp_b,
        UDP_B,
        Interest::READABLE | Interest::WRITABLE,
    )?;
    wait_for(&mut poll, &mut events, "udp receiver writable event", |event| {
        event.token() == UDP_B && event.is_writable()
    })?;
    let sent = udp_a.send_to(b"udp", udp_b_target)?;
    if sent != 3 {
        return Err(format!("udp send_to returned {sent}").into());
    }
    println!("udp_send_ok target={udp_b_target}");
    wait_for(&mut poll, &mut events, "udp receiver readable event", |event| {
        event.token() == UDP_B && event.is_readable()
    })?;
    println!("udp_readable_event_ok");
    let mut udp_buf = [0u8; 16];
    let (n, _from) = udp_b.recv_from(&mut udp_buf)?;
    if n != 3 || &udp_buf[..n] != b"udp" {
        return Err(format!("udp received unexpected datagram: {n} bytes {:?}", &udp_buf[..n]).into());
    }
    println!("udp_recv_ok");
    poll.registry().deregister(&mut udp_a)?;
    poll.registry().deregister(&mut udp_b)?;

    let mut listener = TcpListener::bind("127.0.0.1:0".parse::<SocketAddr>()?)?;
    let bound = listener.local_addr()?;
    // cc9 announce is wildcard and reports [::]:port; connect over IPv4 loopback.
    let target: SocketAddr = format!("127.0.0.1:{}", bound.port()).parse()?;
    println!("listener_bound={bound} target={target}");

    poll.registry().register(&mut listener, LISTENER, Interest::READABLE)?;
    poll.poll(&mut events, Some(Duration::from_millis(150)))?;
    if events
        .iter()
        .any(|event| event.token() == LISTENER && event.is_readable())
    {
        return Err("listener reported readable before any connection".into());
    }
    println!("listener_idle_ok");

    let mut client = TcpStream::connect(target)?;
    println!("tcp_connect_ok");
    wait_for(&mut poll, &mut events, "listener readable event", |event| {
        event.token() == LISTENER && event.is_readable()
    })?;
    println!("listener_readable_event_ok");
    let (mut server, peer) = listener.accept()?;
    println!("tcp_accept_ok peer={peer}");
    poll.registry().deregister(&mut listener)?;

    poll.registry().register(
        &mut client,
        CLIENT,
        Interest::READABLE | Interest::WRITABLE,
    )?;
    poll.registry().register(
        &mut server,
        SERVER,
        Interest::READABLE | Interest::WRITABLE,
    )?;

    wait_for(&mut poll, &mut events, "client writable event", |event| {
        event.token() == CLIENT && event.is_writable()
    })?;
    println!("client_writable_event_ok");

    client.write_all(b"ping")?;
    wait_for(&mut poll, &mut events, "server readable event", |event| {
        event.token() == SERVER && event.is_readable()
    })?;
    println!("server_readable_event_ok");

    let mut buf = [0u8; 4];
    server.read_exact(&mut buf)?;
    if &buf != b"ping" {
        return Err(format!("server received unexpected bytes: {buf:?}").into());
    }
    println!("server_read_ping_ok");

    server.write_all(b"pong")?;
    wait_for(&mut poll, &mut events, "client readable event", |event| {
        event.token() == CLIENT && event.is_readable()
    })?;
    println!("client_readable_event_ok");

    let mut reply = [0u8; 4];
    client.read_exact(&mut reply)?;
    if &reply != b"pong" {
        return Err(format!("client received unexpected bytes: {reply:?}").into());
    }
    println!("client_read_pong_ok");

    poll.registry().deregister(&mut client)?;
    poll.registry().deregister(&mut server)?;
    println!("MIO_TEST_PASS");
    Ok(())
}
