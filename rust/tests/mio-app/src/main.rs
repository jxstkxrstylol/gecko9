use mio::net::{TcpListener, TcpStream};
use mio::{Events, Interest, Poll, Token, Waker};
use std::io::{Read, Write};
use std::net::SocketAddr;
use std::time::Duration;

const CLIENT: Token = Token(1);
const SERVER: Token = Token(2);
const WAKE: Token = Token(3);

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

    let listener = TcpListener::bind("127.0.0.1:0".parse::<SocketAddr>()?)?;
    let bound = listener.local_addr()?;
    // cc9 announce is wildcard and reports [::]:port; connect over IPv4 loopback.
    let target: SocketAddr = format!("127.0.0.1:{}", bound.port()).parse()?;
    println!("listener_bound={bound} target={target}");

    let mut client = TcpStream::connect(target)?;
    let (mut server, peer) = listener.accept()?;
    println!("tcp_connected peer={peer}");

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
