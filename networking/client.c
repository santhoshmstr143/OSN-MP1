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

#define MAX_INFLIGHT 10

static int should_drop(float loss_rate)
{
    if (loss_rate <= 0.0f)
        return 0;
    return (rand() / (float)RAND_MAX) < loss_rate;
}

typedef struct
{
    struct sham_header hdr;
    char data[SHAM_DATA_MAXLEN];
    int data_len;
    int sent;
    struct timeval sent_time;
    int acked;
} pkt_entry_t;

static int is_timeout(struct timeval t)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    long diff_ms = (now.tv_sec - t.tv_sec) * 1000 + (now.tv_usec - t.tv_usec) / 1000;
    return diff_ms >= 500;
}

// ############## LLM Generated Code Begins ##############
static void do_four_way_close_client(int sfd, struct sockaddr_in *serv, socklen_t serv_len, uint32_t my_seq)
{
    struct sham_header fin_hdr = {
        .seq_num = my_seq,
        .ack_num = 0,
        .flags = SHAM_FIN,
        .window_size = SHAM_DEFAULT_WINDOW};

    sendto(sfd, &fin_hdr, sizeof(fin_hdr), 0, (struct sockaddr *)serv, serv_len);
    log_event("SND FIN SEQ=%u", fin_hdr.seq_num);
    printf("Client -> Server: Sent FIN (SEQ=%u)\n", fin_hdr.seq_num);

    // Wait for ACK
    struct sham_header hdr;
    struct timeval timeout_start;
    gettimeofday(&timeout_start, NULL);

    while (1)
    {
        struct timeval now, timeout = {0, 100000}; 
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sfd, &rfds);

        gettimeofday(&now, NULL);
        if ((now.tv_sec - timeout_start.tv_sec) > 5)
            break; 

        int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
        if (r > 0 && FD_ISSET(sfd, &rfds))
        {
            ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)serv, &serv_len);
            if (n >= (ssize_t)sizeof(hdr) && (hdr.flags & SHAM_ACK) && hdr.ack_num == fin_hdr.seq_num + 1)
            {
                log_event("RCV ACK FOR FIN");
                printf("Server -> Client: Received ACK for FIN\n");
                break;
            }
        }
    }

    
    gettimeofday(&timeout_start, NULL);
    while (1)
    {
        struct timeval now, timeout = {0, 100000}; 
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sfd, &rfds);

        gettimeofday(&now, NULL);
        if ((now.tv_sec - timeout_start.tv_sec) > 5)
            break; 

        int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
        if (r > 0 && FD_ISSET(sfd, &rfds))
        {
            ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)serv, &serv_len);
            if (n >= (ssize_t)sizeof(hdr) && (hdr.flags & SHAM_FIN))
            {
                log_event("RCV FIN SEQ=%u", hdr.seq_num);
                printf("Server -> Client: Received FIN (SEQ=%u)\n", hdr.seq_num);

                struct sham_header final_ack = {
                    .seq_num = my_seq + 1,
                    .ack_num = hdr.seq_num + 1,
                    .flags = SHAM_ACK,
                    .window_size = SHAM_DEFAULT_WINDOW};
                sendto(sfd, &final_ack, sizeof(final_ack), 0, (struct sockaddr *)serv, serv_len);
                log_event("SND ACK FOR FIN");
                printf("Client -> Server: Sent final ACK (ACK=%u)\n", hdr.seq_num + 1);
                return;
            }
        }
    }
}
// ############## LLM Generated Code Ends ################
int main(int argc, char *argv[])
{
    if (argc < 4)
    {
        fprintf(stderr, "Usage:\n");
        fprintf(stderr, "  ./client <srv_ip> <srv_port> <input_file> <output_file> [loss_rate]\n");
        fprintf(stderr, "  ./client <srv_ip> <srv_port> --chat [loss_rate]\n");
        exit(1);
    }

    srand(time(0));

    char *srv_ip = argv[1];
    int srv_port = atoi(argv[2]);
    int chat_mode = (argc >= 4 && strcmp(argv[3], "--chat") == 0);
    float loss_rate = 0.0f;

    if (chat_mode)
    {
        if (argc > 4)
            loss_rate = atof(argv[4]);
    }
    else
    {
        if (argc < 5)
        {
            fprintf(stderr, "File transfer mode requires input and output files\n");
            exit(1);
        }
        if (argc > 5)
            loss_rate = atof(argv[5]);
    }

    int sfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sfd < 0)
    {
        perror("socket");
        exit(1);
    }

    struct sockaddr_in serv;
    socklen_t serv_len = sizeof(serv);
    memset(&serv, 0, sizeof(serv));
    serv.sin_family = AF_INET;
    serv.sin_port = htons(srv_port);
    if (inet_pton(AF_INET, srv_ip, &serv.sin_addr) <= 0)
    {
        fprintf(stderr, "Invalid server IP\n");
        exit(1);
    }

    open_log("client_log.txt");

    uint32_t cli_iss = (uint32_t)rand();
    uint32_t serv_iss = 0;
    uint32_t my_seq = cli_iss + 1; 

    // // ############## LLM Generated Code Begins ##############
    struct sham_header sh_syn = {
        .seq_num = cli_iss,
        .ack_num = 0,
        .flags = SHAM_SYN,
        .window_size = SHAM_DEFAULT_WINDOW};

    sendto(sfd, &sh_syn, sizeof(sh_syn), 0, (struct sockaddr *)&serv, serv_len);
    log_event("SND SYN SEQ=%u", cli_iss);
    printf("Client -> Server: Sent SYN (SEQ=%u)\n", cli_iss);

    struct sham_header hdr;
    for (;;)
    {
        ssize_t n = recvfrom(sfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)&serv, &serv_len);
        if (n >= (ssize_t)sizeof(hdr) && (hdr.flags & SHAM_SYN) && (hdr.flags & SHAM_ACK))
        {
            if (hdr.ack_num == cli_iss + 1)
            {
                log_event("RCV SYN-ACK SEQ=%u ACK=%u", hdr.seq_num, hdr.ack_num);
                printf("Server -> Client: Received SYN-ACK (SEQ=%u, ACK=%u)\n", hdr.seq_num, hdr.ack_num);
                serv_iss = hdr.seq_num;
                break;
            }
        }
    }// ############## LLM Generated Code Ends ################

    struct sham_header sh_ack = {
        .seq_num = cli_iss + 1,
        .ack_num = serv_iss + 1,
        .flags = SHAM_ACK,
        .window_size = SHAM_DEFAULT_WINDOW};
    sendto(sfd, &sh_ack, sizeof(sh_ack), 0, (struct sockaddr *)&serv, serv_len);
    log_event("SND ACK FOR SYN");
    printf("Client -> Server: Sent ACK (ACK=%u)\n", serv_iss + 1);

    if (!chat_mode)
    {
        struct
        {
            struct sham_header hdr;
            char name[256];
        } namepkt;

        memset(&namepkt, 0, sizeof(namepkt));
        namepkt.hdr.seq_num = cli_iss + 1;
        namepkt.hdr.flags = SHAM_FILENAME;
        strncpy(namepkt.name, argv[4], sizeof(namepkt.name) - 1);

        sendto(sfd, &namepkt, sizeof(namepkt), 0, (struct sockaddr *)&serv, serv_len);
        log_event("SND FILENAME=%s", argv[4]);

        
        FILE *fin = fopen(argv[3], "rb");
        if (!fin)
        {
            perror("fopen input");
            exit(1);
        }

        int pkt_cap = 1024;
        pkt_entry_t *pkts = malloc(pkt_cap * sizeof(pkt_entry_t));
        if (!pkts)
        {
            perror("malloc");
            exit(1);
        }
        int pkt_count = 0;
        uint32_t seq_base = cli_iss + 1;

        while (!feof(fin))
        {
            if (pkt_count == pkt_cap)
            {
                pkt_cap *= 2;
                pkt_entry_t *tmp = realloc(pkts, pkt_cap * sizeof(pkt_entry_t));
                if (!tmp)
                {
                    perror("realloc");
                    exit(1);
                }
                pkts = tmp;
            }
            pkt_entry_t *pkt = &pkts[pkt_count];
            pkt->hdr.seq_num = seq_base + pkt_count * SHAM_DATA_MAXLEN;
            pkt->hdr.ack_num = 0;
            pkt->hdr.flags = 0;
            pkt->hdr.window_size = SHAM_DEFAULT_WINDOW;
            pkt->data_len = fread(pkt->data, 1, SHAM_DATA_MAXLEN, fin);
            pkt->sent = pkt->acked = 0;
            if (pkt->data_len > 0)
                pkt_count++;
        }
        fclose(fin);

        if (pkt_count == 0)
        {
            fprintf(stderr, "No data to send\n");
            exit(1);
        }

        int wnd = MAX_INFLIGHT, base = 0, all_acked = 0;
        uint16_t receiver_window = SHAM_DEFAULT_WINDOW;

        while (!all_acked)
        {
            
            for (int i = base; i < pkt_count && i - base < wnd; i++)
            {
                if (!pkts[i].sent || (pkts[i].sent && !pkts[i].acked && is_timeout(pkts[i].sent_time)))
                {
                    uint32_t bytes_in_flight = 0;
                    for (int j = base; j < i; j++)
                    {
                        if (pkts[j].sent && !pkts[j].acked)
                        {
                            bytes_in_flight += pkts[j].data_len;
                        }
                    }
                    if (bytes_in_flight + pkts[i].data_len > receiver_window)
                        break;

                    struct msghdr msg;
                    struct iovec iov[2];
                    iov[0].iov_base = &pkts[i].hdr;
                    iov[0].iov_len = sizeof(struct sham_header);
                    iov[1].iov_base = pkts[i].data;
                    iov[1].iov_len = pkts[i].data_len;
                    msg.msg_name = &serv;
                    msg.msg_namelen = serv_len;
                    msg.msg_iov = iov;
                    msg.msg_iovlen = 2;
                    msg.msg_control = NULL;
                    msg.msg_controllen = 0;
                    msg.msg_flags = 0;

                    sendmsg(sfd, &msg, 0);

                    if (!pkts[i].sent)
                    {
                        log_event("SND DATA SEQ=%u LEN=%d", pkts[i].hdr.seq_num, pkts[i].data_len);
                    }
                    else
                    {
                        log_event("TIMEOUT SEQ=%u", pkts[i].hdr.seq_num);
                        log_event("RETX DATA SEQ=%u LEN=%d", pkts[i].hdr.seq_num, pkts[i].data_len);
                    }

                    pkts[i].sent = 1;
                    gettimeofday(&pkts[i].sent_time, NULL);
                }
            }

            
            struct timeval timeout = {0, 100000};
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(sfd, &rfds);

            int r = select(sfd + 1, &rfds, NULL, NULL, &timeout);
            if (r > 0 && FD_ISSET(sfd, &rfds))
            {
                struct sham_header rxack;
                ssize_t n = recvfrom(sfd, &rxack, sizeof(rxack), 0, (struct sockaddr *)&serv, &serv_len);

                if (n >= (ssize_t)sizeof(rxack) && (rxack.flags & SHAM_ACK))
                {
                    log_event("RCV ACK=%u", rxack.ack_num);

                    if (rxack.window_size != receiver_window)
                    {
                        receiver_window = rxack.window_size;
                        log_event("FLOW WIN UPDATE=%d", receiver_window);
                    }

                    for (int i = base; i < pkt_count; i++)
                    {
                        if (pkts[i].hdr.seq_num + pkts[i].data_len <= rxack.ack_num)
                        {
                            pkts[i].acked = 1;
                        }
                    }

                    while (base < pkt_count && pkts[base].acked)
                        base++;
                    if (base == pkt_count)
                        all_acked = 1;
                }
            }
        }

        
        my_seq = seq_base + pkt_count * SHAM_DATA_MAXLEN;
        free(pkts);
        do_four_way_close_client(sfd, &serv, serv_len, my_seq);
    }
    else
    {
        // ############## LLM Generated Code Begins ##############
        printf("Chat mode started. Type '/quit' to exit.\n");
        fflush(stdout);

        
        char input_buffer[1024];
        int should_quit = 0;

        while (!should_quit)
        {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(0, &fds);      
            FD_SET(sfd, &fds);    
            int maxfd = sfd;

            struct timeval timeout = {1, 0}; 
            int r = select(maxfd + 1, &fds, NULL, NULL, &timeout);

            if (r < 0)
            {
                if (errno == EINTR)
                    continue;
                perror("select");
                break;
            }

            
            if (FD_ISSET(0, &fds))
            {
                if (fgets(input_buffer, sizeof(input_buffer), stdin) != NULL)
                {
                    if (strncmp(input_buffer, "/quit", 5) == 0)
                    {
                        printf("Initiating disconnect...\n");
                        should_quit = 1;
                        do_four_way_close_client(sfd, &serv, serv_len, my_seq);
                        break;
                    }
                    if (!should_drop(loss_rate))
                    {
                        struct sham_header data_hdr = {
                            .seq_num = 0,
                            .ack_num = 0,
                            .flags = 0, 
                            .window_size = SHAM_DEFAULT_WINDOW};

                        struct msghdr msg;
                        struct iovec iov[2];
                        iov[0].iov_base = &data_hdr;
                        iov[0].iov_len = sizeof(data_hdr);
                        iov[1].iov_base = input_buffer;
                        iov[1].iov_len = strlen(input_buffer);

                        memset(&msg, 0, sizeof(msg));
                        msg.msg_name = (struct sockaddr *)&serv;
                        msg.msg_namelen = serv_len;
                        msg.msg_iov = iov;
                        msg.msg_iovlen = 2;

                        sendmsg(sfd, &msg, 0);
                    }
                    fflush(stdout);
                }
                else
                {
                    printf("\nDisconnecting...\n");
                    do_four_way_close_client(sfd, &serv, serv_len, my_seq);
                    break;
                }
            }

            if (FD_ISSET(sfd, &fds))
            {
                char net_buffer[1100];
                ssize_t n = recvfrom(sfd, net_buffer, sizeof(net_buffer) - 1, 0, (struct sockaddr *)&serv, &serv_len);

                if (n > 0)
                {
                    if (n >= (ssize_t)sizeof(struct sham_header))
                    {
                        struct sham_header *ctrl_hdr = (struct sham_header *)net_buffer;

                        if (ctrl_hdr->flags & SHAM_FIN)
                        {
                            log_event("RCV FIN SEQ=%u", ctrl_hdr->seq_num);
                            printf("\nServer initiated disconnect.\n");
                            struct sham_header ack_fin = {
                                .seq_num = my_seq,
                                .ack_num = ctrl_hdr->seq_num + 1,
                                .flags = SHAM_ACK,
                                .window_size = SHAM_DEFAULT_WINDOW};
                            sendto(sfd, &ack_fin, sizeof(ack_fin), 0, (struct sockaddr *)&serv, serv_len);
                            log_event("SND ACK FOR FIN");

                            
                            struct sham_header our_fin = {
                                .seq_num = my_seq + 1,
                                .ack_num = 0,
                                .flags = SHAM_FIN,
                                .window_size = SHAM_DEFAULT_WINDOW};
                            sendto(sfd, &our_fin, sizeof(our_fin), 0, (struct sockaddr *)&serv, serv_len);
                            log_event("SND FIN SEQ=%u", our_fin.seq_num);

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
                                    ssize_t ack_n = recvfrom(sfd, &final_ack, sizeof(final_ack), 0, (struct sockaddr *)&serv, &serv_len);
                                    if (ack_n >= (ssize_t)sizeof(final_ack) && (final_ack.flags & SHAM_ACK) && final_ack.ack_num == our_fin.seq_num + 1)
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
                            char *payload = net_buffer + sizeof(struct sham_header);
                            ssize_t payload_len = n - sizeof(struct sham_header);

                            if (payload_len > 0)
                            {
                                fwrite(payload, 1, payload_len, stdout);
                                fflush(stdout);
                            }
                        }
                    }
                    else
                    {
                        net_buffer[n] = '\0';
                        printf("\n%s", net_buffer);
                        fflush(stdout);
                    }
                }
            }
        }
        // ############## LLM Generated Code Ends ################
        printf("Chat session ended.\n");
    }

    close_log();
    close(sfd);
    return 0;
}