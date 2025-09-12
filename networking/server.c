#include "sham.h"
#include "logging.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <openssl/md5.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <time.h>
#include <errno.h>

typedef struct
{
    uint32_t seq_num;
    char data[SHAM_DATA_MAXLEN];
    int data_len;
    int used;
} recv_buffer_t;

static int should_drop(float loss_rate)
{
    if (loss_rate <= 0.0f)
        return 0;
    return (rand() / (float)RAND_MAX) < loss_rate;
}

static void set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void calculate_md5(const char *filename)
{
    FILE *file = fopen(filename, "rb");
    if (!file)
        return;

    MD5_CTX ctx;
    MD5_Init(&ctx);

    unsigned char buffer[1024], digest[MD5_DIGEST_LENGTH];
    size_t bytes;
    while ((bytes = fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        MD5_Update(&ctx, buffer, bytes);
    }

    MD5_Final(digest, &ctx);
    fclose(file);

    printf("MD5: ");
    for (int i = 0; i < MD5_DIGEST_LENGTH; i++)
    {
        printf("%02x", digest[i]);
    }
    printf("\n");
}

static void do_four_way_close_server(int sfd, struct sockaddr_in *cli, socklen_t cli_len, uint32_t my_seq)
{
    struct sham_header fin_hdr = {
        .seq_num = my_seq,
        .ack_num = 0,
        .flags = SHAM_FIN,
        .window_size = SHAM_DEFAULT_WINDOW};

    sendto(sfd, &fin_hdr, sizeof(fin_hdr), 0, (struct sockaddr *)cli, cli_len);
    log_event("SND FIN SEQ=%u", fin_hdr.seq_num);

    // Wait for ACK
    struct sham_header hdr;
    struct timeval timeout_start;
    gettimeofday(&timeout_start, NULL);

    while (1)
    {
        struct timeval now, timeout = {0, 100000}; // 100ms timeout
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sfd, &rfds);

        gettimeofday(&now, NULL);
        if ((now.tv_sec - timeout_start.tv_sec) > 5)
            break; // 5 second overall timeout

        int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
        if (r > 0 && FD_ISSET(sfd, &rfds))
        {
            ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)cli, &cli_len);
            if (n >= sizeof(hdr) && (hdr.flags & SHAM_ACK) && hdr.ack_num == fin_hdr.seq_num + 1)
            {
                log_event("RCV ACK FOR FIN");
                break;
            }
        }
    }

    // Wait for client's FIN
    gettimeofday(&timeout_start, NULL);
    while (1)
    {
        struct timeval now, timeout = {0, 100000}; // 100ms timeout
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sfd, &rfds);

        gettimeofday(&now, NULL);
        if ((now.tv_sec - timeout_start.tv_sec) > 5)
            break; // 5 second overall timeout

        int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
        if (r > 0 && FD_ISSET(sfd, &rfds))
        {
            ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)cli, &cli_len);
            if (n >= sizeof(hdr) && (hdr.flags & SHAM_FIN))
            {
                log_event("RCV FIN SEQ=%u", hdr.seq_num);

                struct sham_header final_ack = {
                    .seq_num = my_seq + 1,
                    .ack_num = hdr.seq_num + 1,
                    .flags = SHAM_ACK,
                    .window_size = SHAM_DEFAULT_WINDOW};
                sendto(sfd, &final_ack, sizeof(final_ack), 0, (struct sockaddr *)cli, cli_len);
                log_event("SND ACK FOR FIN");
                return;
            }
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: ./server <port> [--chat] [loss_rate]\n");
        exit(1);
    }

    srand(time(0));

    int port = atoi(argv[1]);
    int chat_mode = 0;
    float loss_rate = 0.0f;

    for (int i = 2; i < argc; i++)
    {
        if (strcmp(argv[i], "--chat") == 0)
        {
            chat_mode = 1;
        }
        else
        {
            loss_rate = atof(argv[i]);
        }
    }

    open_log("server_log.txt");

    int sfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sfd < 0)
    {
        perror("socket");
        exit(1);
    }

    struct sockaddr_in serv, cli;
    socklen_t cli_len = sizeof(cli);
    memset(&serv, 0, sizeof(serv));
    serv.sin_family = AF_INET;
    serv.sin_addr.s_addr = INADDR_ANY;
    serv.sin_port = htons(port);

    if (bind(sfd, (struct sockaddr *)&serv, sizeof(serv)) < 0)
    {
        perror("bind");
        exit(1);
    }

    if (chat_mode)
    {
        printf("Chat server started on port %d. Type '/quit' to exit.\n", port);
    }
    else
    {
        printf("File server started on port %d. Waiting for connections...\n", port);
    }
    fflush(stdout);

    // === THREE-WAY HANDSHAKE ===
    struct sham_header hdr;
    memset(&cli, 0, sizeof(cli));

    for (;;)
    {
        ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)&cli, &cli_len);
        if (n >= sizeof(hdr) && (hdr.flags & SHAM_SYN))
        {
            log_event("RCV SYN SEQ=%u", hdr.seq_num);
            printf("Client -> Server: Received SYN (SEQ=%u)\n", hdr.seq_num);
            break;
        }
    }

    uint32_t cli_iss = hdr.seq_num;
    uint32_t serv_iss = (uint32_t)rand();
    uint32_t my_seq = serv_iss + 1; // Track our sequence number

    struct sham_header synack = {
        .seq_num = serv_iss,
        .ack_num = cli_iss + 1,
        .flags = SHAM_SYN | SHAM_ACK,
        .window_size = SHAM_DEFAULT_WINDOW};
    sendto(sfd, &synack, sizeof(synack), 0, (struct sockaddr *)&cli, cli_len);
    log_event("SND SYN-ACK SEQ=%u ACK=%u", serv_iss, cli_iss + 1);
    printf("Server -> Client: Sent SYN-ACK (SEQ=%u, ACK=%u)\n", serv_iss, cli_iss + 1);

    for (;;)
    {
        ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)&cli, &cli_len);
        if (n >= sizeof(hdr) && (hdr.flags & SHAM_ACK) && hdr.ack_num == serv_iss + 1)
        {
            log_event("RCV ACK FOR SYN");
            printf("Client -> Server: Received ACK (ACK=%u)\n", serv_iss + 1);
            break;
        }
    }

    if (!chat_mode)
    {
        // === FILE TRANSFER MODE ===
        printf("Connection established. Receiving file...\n");
        fflush(stdout);

        char outfilename[256] = "recv_file.tmp"; // default
        int got_name = 0;

        while (!got_name)
        {
            char buf[1500];
            struct sham_header *hdr = (struct sham_header *)buf;
            ssize_t n = recvfrom(sfd, buf, sizeof(buf), 0, (struct sockaddr *)&cli, &cli_len);
            if (n >= (ssize_t)sizeof(struct sham_header) && (hdr->flags & SHAM_FILENAME))
            {
                strncpy(outfilename, buf + sizeof(struct sham_header), sizeof(outfilename) - 1);
                outfilename[sizeof(outfilename) - 1] = '\0';
                log_event("RCV FILENAME=%s", outfilename);
                got_name = 1;
            }
        }

        FILE *fout = fopen(outfilename, "wb");
        if (!fout)
        {
            perror("fopen");
            exit(1);
        }

        uint32_t expected_seq = cli_iss + 1;
        recv_buffer_t buffers[2000];
        memset(buffers, 0, sizeof(buffers));
        uint16_t cur_win = SHAM_DEFAULT_WINDOW;
        int closed = 0;

        while (!closed)
        {
            char pkt[sizeof(struct sham_header) + SHAM_DATA_MAXLEN];
            ssize_t rcvd = recvfrom(sfd, pkt, sizeof(pkt), 0, (struct sockaddr *)&cli, &cli_len);

            if (rcvd < (ssize_t)sizeof(struct sham_header))
                continue;

            struct sham_header *ph = (struct sham_header *)pkt;
            char *data = pkt + sizeof(struct sham_header);
            int dlen = rcvd - sizeof(struct sham_header);

            if (ph->flags & SHAM_FIN)
            {
                log_event("RCV FIN SEQ=%u", ph->seq_num);
                printf("Client -> Server: Received FIN (SEQ=%u)\n", ph->seq_num);

                struct sham_header ack = {
                    .seq_num = my_seq,
                    .ack_num = ph->seq_num + 1,
                    .flags = SHAM_ACK,
                    .window_size = cur_win};
                sendto(sfd, &ack, sizeof(ack), 0, (struct sockaddr *)&cli, cli_len);
                log_event("SND ACK FOR FIN");

                struct sham_header fin = {
                    .seq_num = my_seq,
                    .ack_num = 0,
                    .flags = SHAM_FIN,
                    .window_size = cur_win};
                sendto(sfd, &fin, sizeof(fin), 0, (struct sockaddr *)&cli, cli_len);
                log_event("SND FIN SEQ=%u", my_seq);
                printf("Server -> Client: Sent FIN (SEQ=%u)\n", my_seq);

                // Wait for final ACK
                struct timeval wait_start;
                gettimeofday(&wait_start, NULL);
                while (1)
                {
                    struct timeval now, timeout = {0, 100000};
                    fd_set rfds;
                    FD_ZERO(&rfds);
                    FD_SET(sfd, &rfds);

                    gettimeofday(&now, NULL);
                    if ((now.tv_sec - wait_start.tv_sec) > 2)
                        break;

                    int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
                    if (r > 0 && FD_ISSET(sfd, &rfds))
                    {
                        struct sham_header final_ack;
                        ssize_t n = recvfrom(sfd, &final_ack, sizeof(final_ack), 0, (struct sockaddr *)&cli, &cli_len);
                        if (n >= sizeof(final_ack) && (final_ack.flags & SHAM_ACK) && final_ack.ack_num == my_seq + 1)
                        {
                            log_event("RCV ACK=%u", final_ack.ack_num);
                            printf("Client -> Server: Received final ACK (ACK=%u)\n", final_ack.ack_num);
                            closed = 1;
                            break;
                        }
                    }
                }
                break;
            }

            if (dlen > 0)
            {
                if (should_drop(loss_rate))
                {
                    log_event("DROP DATA SEQ=%u", ph->seq_num);
                    continue;
                }

                log_event("RCV DATA SEQ=%u LEN=%d", ph->seq_num, dlen);

                if (ph->seq_num == expected_seq)
                {
                    fwrite(data, 1, dlen, fout);
                    expected_seq += dlen;

                    // Check buffered packets
                    int found = 1;
                    while (found)
                    {
                        found = 0;
                        for (int i = 0; i < 100; i++)
                        {
                            if (buffers[i].used && buffers[i].seq_num == expected_seq)
                            {
                                fwrite(buffers[i].data, 1, buffers[i].data_len, fout);
                                expected_seq += buffers[i].data_len;
                                buffers[i].used = 0;
                                found = 1;
                                break;
                            }
                        }
                    }
                }
                else if (ph->seq_num > expected_seq)
                {
                    // Buffer out-of-order packet
                    for (int i = 0; i < 100; i++)
                    {
                        if (!buffers[i].used)
                        {
                            buffers[i].seq_num = ph->seq_num;
                            buffers[i].data_len = dlen;
                            memcpy(buffers[i].data, data, dlen);
                            buffers[i].used = 1;
                            break;
                        }
                    }
                }

                struct sham_header ack = {
                    .seq_num = my_seq,
                    .ack_num = expected_seq,
                    .flags = SHAM_ACK,
                    .window_size = cur_win};
                sendto(sfd, &ack, sizeof(ack), 0, (struct sockaddr *)&cli, cli_len);
                log_event("SND ACK=%u WIN=%u", expected_seq, cur_win);
            }
        }

        fclose(fout);
        printf("File transfer completed.\n");
        calculate_md5(outfilename);
    }
    else
    {
        // === FIXED CHAT MODE ===
        printf("Client connected. Chat started.\n");
        // printf("Server> ");
        fflush(stdout);

        // DON'T set stdin to non-blocking - this causes issues
        char input_buffer[1024];
        int should_quit = 0;

        while (!should_quit)
        {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(0, &fds);      // stdin
            FD_SET(sfd, &fds);    // socket
            int maxfd = sfd;

            struct timeval timeout = {1, 0}; // 1 second timeout
            int r = select(maxfd + 1, &fds, NULL, NULL, &timeout);

            if (r < 0)
            {
                if (errno == EINTR)
                    continue;
                perror("select");
                break;
            }

            // Handle user input from stdin
            if (FD_ISSET(0, &fds))
            {
                if (fgets(input_buffer, sizeof(input_buffer), stdin) != NULL)
                {
                    // Check for /quit command
                    if (strncmp(input_buffer, "/quit", 5) == 0)
                    {
                        printf("Initiating disconnect...\n");
                        should_quit = 1;
                        do_four_way_close_server(sfd, &cli, cli_len, my_seq);
                        break;
                    }

                    // Send chat message with proper header (simulate packet loss)
                    if (!should_drop(loss_rate))
                    {
                        struct sham_header data_hdr = {
                            .seq_num = 0,
                            .ack_num = 0,
                            .flags = 0, // zero = regular data packet
                            .window_size = SHAM_DEFAULT_WINDOW};

                        struct msghdr msg;
                        struct iovec iov[2];
                        iov[0].iov_base = &data_hdr;
                        iov[0].iov_len = sizeof(data_hdr);
                        iov[1].iov_base = input_buffer;
                        iov[1].iov_len = strlen(input_buffer);

                        memset(&msg, 0, sizeof(msg));
                        msg.msg_name = (struct sockaddr *)&cli;
                        msg.msg_namelen = cli_len;
                        msg.msg_iov = iov;
                        msg.msg_iovlen = 2;

                        sendmsg(sfd, &msg, 0);
                    }
                    
                    // Print prompt for next input
                    // printf("Server> ");
                    fflush(stdout);
                }
                else
                {
                    // Handle EOF on stdin (Ctrl+D)
                    printf("\nDisconnecting...\n");
                    do_four_way_close_server(sfd, &cli, cli_len, my_seq);
                    break;
                }
            }

            // Handle network input
            if (FD_ISSET(sfd, &fds))
            {
                char net_buffer[1100];
                ssize_t n = recvfrom(sfd, net_buffer, sizeof(net_buffer) - 1, 0, (struct sockaddr *)&cli, &cli_len);

                if (n > 0)
                {
                    // Check if it's a control packet
                    if (n >= (ssize_t)sizeof(struct sham_header))
                    {
                        struct sham_header *ctrl_hdr = (struct sham_header *)net_buffer;

                        if (ctrl_hdr->flags & SHAM_FIN)
                        {
                            log_event("RCV FIN SEQ=%u", ctrl_hdr->seq_num);
                            printf("\nClient initiated disconnect.\n");

                            // Send ACK for FIN
                            struct sham_header ack_fin = {
                                .seq_num = my_seq,
                                .ack_num = ctrl_hdr->seq_num + 1,
                                .flags = SHAM_ACK,
                                .window_size = SHAM_DEFAULT_WINDOW};
                            sendto(sfd, &ack_fin, sizeof(ack_fin), 0, (struct sockaddr *)&cli, cli_len);
                            log_event("SND ACK FOR FIN");
                            printf("Server -> Client: Sent ACK for FIN\n");

                            // Send our FIN
                            struct sham_header our_fin = {
                                .seq_num = my_seq + 1,
                                .ack_num = 0,
                                .flags = SHAM_FIN,
                                .window_size = SHAM_DEFAULT_WINDOW};
                            sendto(sfd, &our_fin, sizeof(our_fin), 0, (struct sockaddr *)&cli, cli_len);
                            log_event("SND FIN SEQ=%u", our_fin.seq_num);

                            // Wait for final ACK
                            struct timeval wait_start;
                            gettimeofday(&wait_start, NULL);
                            while (1)
                            {
                                struct timeval now, wait_timeout = {0, 100000};
                                fd_set wait_fds;
                                FD_ZERO(&wait_fds);
                                FD_SET(sfd, &wait_fds);

                                gettimeofday(&now, NULL);
                                if ((now.tv_sec - wait_start.tv_sec) > 2)
                                    break;

                                int wait_r = select(sfd + 1, &wait_fds, NULL, NULL, &wait_timeout);
                                if (wait_r > 0 && FD_ISSET(sfd, &wait_fds))
                                {
                                    struct sham_header final_ack;
                                    ssize_t ack_n = recvfrom(sfd, &final_ack, sizeof(final_ack), 0, (struct sockaddr *)&cli, &cli_len);
                                    if (ack_n >= sizeof(final_ack) && (final_ack.flags & SHAM_ACK) && final_ack.ack_num == our_fin.seq_num + 1)
                                    {
                                        log_event("RCV ACK=%u", final_ack.ack_num);
                                        should_quit = 1;
                                        break;
                                    }
                                }
                            }
                            should_quit = 1;
                            break;
                        }
                        else if ((ctrl_hdr->flags & (SHAM_SYN | SHAM_ACK | SHAM_FIN | SHAM_FILENAME)) == 0)
                        {
                            // This is a data packet with a sham_header prefix
                            char *payload = net_buffer + sizeof(struct sham_header);
                            ssize_t payload_len = n - sizeof(struct sham_header);

                            if (payload_len > 0)
                            {
                                // printf("\nClient> ");
                                fwrite(payload, 1, payload_len, stdout);
                                // printf("Server> ");
                                fflush(stdout);
                            }
                        }
                    }
                    else
                    {
                        // Regular chat message (fallback)
                        net_buffer[n] = '\0';
                        printf("\n%s", net_buffer);
                        // printf("Server> ");
                        fflush(stdout);
                    }
                }
            }
        }

        printf("Chat session ended.\n");
    }

    close_log();
    close(sfd);
    return 0;
}