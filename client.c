#include "global.h"
#include "board.h"
#include "move.h"
#include "comm.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>
#include <assert.h>

#define MAX_DEPTH 5 // Max depth for minimax

/**********************************************************/
Position gamePosition;       // Position we are going to use

Move moveReceived;           // temporary move to retrieve opponent's choice
Move myMove;                 // move to save our choice and send it to the server

char myColor;                // to store our color
int mySocket;                // our socket
char msg;                    // used to store the received message

char *agentName = "MyAgent!";  //default name.. change it! keep in mind MAX_NAME_LENGTH
char *ip = "127.0.0.1";        // default ip (local machine)
int useAlphaBeta = 1;         // 1: activate a-b pruning, 0: deactivate

/**********************************************************/

// Evaluation function
int evaluatePosition(Position *pos) {
    int myPieces = 0, opponentPieces = 0;

    for (int i = 0; i < ARRAY_BOARD_SIZE; i++) {
        for (int j = 0; j < ARRAY_BOARD_SIZE; j++) {
            if (pos->board[i][j] == myColor)
                myPieces++;
            else if (pos->board[i][j] == getOtherSide(myColor))
                opponentPieces++;
        }
    }
    return myPieces - opponentPieces;
}

int minimax(Position *pos, int depth, int alpha, int beta, int maximizingPlayer) {
    if (depth == 0 || (!canMove(pos, myColor) && !canMove(pos, getOtherSide(myColor)))) {
        return evaluatePosition(pos); // Return the evaluation value
    }

    if (maximizingPlayer) {
        int maxEval = -10000;
        for (int i = 0; i < ARRAY_BOARD_SIZE; i++) {
            for (int j = 0; j < ARRAY_BOARD_SIZE; j++) {
                if (pos->board[i][j] == EMPTY) {
                    Move move = {{i, j}, myColor};
                    if (isLegalMove(pos, &move)) {
                        Position newPos = *pos;
                        doMove(&newPos, &move);
                        int eval = minimax(&newPos, depth - 1, alpha, beta, 0);
                        maxEval = (eval > maxEval) ? eval : maxEval;

                        if (useAlphaBeta) {
                            alpha = (alpha > eval) ? alpha : eval;
                            if (beta <= alpha) return maxEval; // Pruning
                        }
                    }
                }
            }
        }
        return maxEval;
    } else {
        int minEval = 10000;
        for (int i = 0; i < ARRAY_BOARD_SIZE; i++) {
            for (int j = 0; j < ARRAY_BOARD_SIZE; j++) {
                if (pos->board[i][j] == EMPTY) {
                    Move move = {{i, j}, getOtherSide(myColor)};
                    if (isLegalMove(pos, &move)) {
                        Position newPos = *pos;
                        doMove(&newPos, &move);
                        int eval = minimax(&newPos, depth - 1, alpha, beta, 1);
                        minEval = (eval < minEval) ? eval : minEval;

                        if (useAlphaBeta) {
                            beta = (beta < eval) ? beta : eval;
                            if (beta <= alpha) return minEval; // Pruning
                        }
                    }
                }
            }
        }
        return minEval;
    }
}

Move findBestMove(Position *pos) {
    int bestEval = -10000;
    Move bestMove = {{-1, -1}, myColor}; // Invalid move as default

    for (int i = 0; i < ARRAY_BOARD_SIZE; i++) {
        for (int j = 0; j < ARRAY_BOARD_SIZE; j++) {
            if (pos->board[i][j] == EMPTY) {
                Move move = {{i, j}, myColor};
                if (isLegalMove(pos, &move)) {
                    Position newPos = *pos;
                    doMove(&newPos, &move);
                    int eval = minimax(&newPos, MAX_DEPTH, -10000, 10000, 0);
                    if (eval > bestEval) {
                        bestEval = eval;
                        bestMove = move;
                    }
                }
            }
        }
    }
    return bestMove;
}

int main(int argc, char **argv) {
    int c;
    opterr = 0;

    while ((c = getopt(argc, argv, "i:p:h:a:")) != -1) {
        switch (c) {
            case 'h':
                printf("[-i ip] [-p port]\n");
                return 0;
            case 'i':
                ip = optarg;
                break;
            case 'p':
                port = optarg;
                break;
            case 'a':
                useAlphaBeta = atoi(optarg); // Activate/Deactivate
                break;
            case '?':
                if (optopt == 'i' || optopt == 'p')
                    printf("Option -%c requires an argument.\n", (char) optopt);
                else if (isprint(optopt))
                    printf("Unknown option -%c\n", (char) optopt);
                else
                    printf("Unknown option character -%c\n", (char) optopt);
                return 1;
            default:
                return 1;
        }
    }

    printf("Alpha-Beta pruning: %s\n", useAlphaBeta ? "Enabled" : "Disabled");

    connectToTarget(port, ip, &mySocket);

    srand(time(NULL));

    while (1) {
        msg = recvMsg(mySocket);

        switch (msg) {
            case NM_REQUEST_NAME:
                sendName(agentName, mySocket);
                break;

            case NM_NEW_POSITION:
                getPosition(&gamePosition, mySocket);
                printPosition(&gamePosition);
                break;

            case NM_COLOR_W:
                myColor = WHITE;
                break;

            case NM_COLOR_B:
                myColor = BLACK;
                break;

            case NM_PREPARE_TO_RECEIVE_MOVE:
                getMove(&moveReceived, mySocket);
                moveReceived.color = getOtherSide(myColor);
                if (isLegalMove(&gamePosition, &moveReceived)) {
                    doMove(&gamePosition, &moveReceived);
                }
                printPosition(&gamePosition);
                break;

            case NM_REQUEST_MOVE:
                myMove = findBestMove(&gamePosition);
                if (isLegalMove(&gamePosition, &myMove)) {
    				sendMove(&myMove, mySocket);
    				doMove(&gamePosition, &myMove);
				} else {
   					printf("No legal moves available. Passing turn.\n");
				}
                printPosition(&gamePosition);
                break;

            case NM_QUIT:
                close(mySocket);
                return 0;
        }
    }

    return 0;
}