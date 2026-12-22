import socket
import sys
import time

HOST = "127.0.0.1"
PORT = 9090

def main():
    print(f"[*] Connecting to OpenOCD RTT server at {HOST}:{PORT}...")
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    
    connected = False
    for attempt in range(1, 11):
        try:
            s.connect((HOST, PORT))
            connected = True
            print(f"[+] Connected successfully! Streaming live firmware logs:\n" + "="*60)
            break
        except ConnectionRefusedError:
            print(f"[-] Waiting for OpenOCD RTT server (attempt {attempt}/10)...")
            time.sleep(1)

    if not connected:
        print("[!] Could not connect to RTT server.")
        print("[!] Ensure you ran: openocd -f openocd.cfg -c \"rtt_live\" in another terminal.")
        return

    try:
        while True:
            data = s.recv(1024)
            if not data:
                print("\n[!] Connection closed by OpenOCD.")
                break
            sys.stdout.write(data.decode("utf-8", errors="replace"))
            sys.stdout.flush()
    except KeyboardInterrupt:
        print("\n[*] Exiting RTT viewer.")
    finally:
        s.close()

if __name__ == "__main__":
    main()
