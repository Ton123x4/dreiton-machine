; This program uses the host implementation's print_message
; function to display "Hello, world!" in Portuguese.

.external print_message

.bytes message "Olá, mundo!", 0

.function main {
    sendk message
    call print_message
    ret
}
