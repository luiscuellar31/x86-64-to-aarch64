; Variables locales direccionadas con rsp, con un registro guardado debajo de la reserva.
push rbx
sub rsp, 32
mov [rsp], rdi
mov [rsp + 24], rsi
mov rbx, [rsp]
mov rax, [rsp + 24]
add rax, rbx
add rsp, 32
pop rbx
ret
