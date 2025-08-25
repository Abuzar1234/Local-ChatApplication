import tkinter as tk
from tkinter import simpledialog
from socket import socket, AF_INET, SOCK_STREAM
import threading
import select

# Create the main Tkinter window
root = tk.Tk()
root.title("Chat Client")
root.geometry("400x500")

# Add a Label widget for the title
label = tk.Label(root, text="Chat Room", font=("Arial", 14))
label.pack(pady=5)

# Add a Text widget for chat display (read-only)
chat_display = tk.Text(root, height=20, width=50, state='disabled')
chat_display.pack(padx=10, pady=5)

# Create a Frame to hold Entry and Button side-by-side
input_frame = tk.Frame(root)
input_frame.pack(padx=10, pady=5)

# Add an Entry widget for message input (inside frame)
msg_entry = tk.Entry(input_frame, width=30)
# Remove the problematic place() line that was setting width=30 pixels
msg_entry.pack(side='left', padx=5)

# Add a Button widget for sending messages (inside frame)
send_button = tk.Button(input_frame, text="Send", command=lambda: send_message())
send_button.pack(side='left', padx=5)

# Create TCP socket and connect to server
server_ip = "10.0.2.15"  
server_port = 8090
sock = socket(AF_INET, SOCK_STREAM)
try:
    sock.connect((server_ip, server_port))
except Exception as e:
    chat_display.configure(state='normal')
    chat_display.insert(tk.END, f"Connection failed: {e}\nCheck if server is running on {server_ip}:{server_port}.\n")
    chat_display.configure(state='disabled')
    chat_display.see(tk.END)
    root.after(2000, root.destroy)
    exit()

# Function to display messages in Text widget
def display_message(message):
    chat_display.configure(state='normal')
    chat_display.insert(tk.END, message + "\n")
    chat_display.configure(state='disabled')
    chat_display.see(tk.END)

# Function to send messages from Entry
def send_message():
    message = msg_entry.get().strip()
    if message:
        try:
            sock.sendall((message + "\n").encode())
            display_message(f"{username} : {message}")
            msg_entry.delete(0, tk.END)
        except Exception as e:
            display_message(f"Error: Failed to send message: {e}")

# Function to receive server messages
def receive_messages():
    #sock.setblocking(False)  # Non-blocking for messages
    while True:
        try:
            readable, _, _ = select.select([sock], [], [], 0.1)
            if sock in readable:
                data = sock.recv(1024).decode()
                if not data:
                    display_message("Disconnected from server")
                    break
                display_message(data.strip())
                print(f"Received: {data.strip()}")
        except Exception as e:
            display_message(f"Error: Connection lost: {e}")
            break
    try:
        sock.close()
    except:
        pass

# Handle username prompt (blocking for simplicity)
try:
    sock.setblocking(True)  
    prompt = sock.recv(1024).decode().strip()
    username = simpledialog.askstring("Username", "Enter username:", parent=root)
    if not username or username.strip() == "":
        username = "Anonymous"
    sock.sendall((username + "\n").encode())
except Exception as e:
    display_message(f"Error: Failed to get username prompt: {e}")
    root.after(2000, root.destroy)
    exit()

# Bind Enter key to send_message 
msg_entry.bind("<Return>", lambda _: send_message())

# Start thread to receive messages
threading.Thread(target=receive_messages, daemon=True).start()

# Start the Tkinter event loop
root.mainloop()

# Clean up socket on GUI close
try:
    sock.close()
except:
    pass
