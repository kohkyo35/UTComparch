/*******************************************************
Name1: Ohkyo Kwon
Name2: Alex 
UTEID: ok2769
UTEID: ak
*******************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define MAX_LINE_LENGTH 255
#define MAX_LABEL_LEN   20
#define MAX_SYMBOLS     255

enum { DONE, OK, EMPTY_LINE };//this return codes for readAndParse
//DONE - end of file
//ok - successfully parsed line
//EMPTY_LINE - line is empty or comment

//symbol-table definition
typedef struct {
    char label[MAX_LABEL_LEN];
    int address;
} Symbol;

//global symbol table
//Symbol table array and count
Symbol symbolTable[MAX_SYMBOLS];
int symbolCount = 0;

//Function Prototypes
int readAndParse(FILE *, char *, char **, char **, char **, char **, char **, char **);
int toNum(char *);

int isOpcode(char *);
int symbolExists(const char *);
void addSymbol(const char *, int);
int getLCIncrement(const char *, const char *);

void pass1(FILE *);
void pass2(FILE *, FILE *);

//MAIN

int main(int argc, char *argv[])
//argc: number of arguments argv: input and output file names
{
    FILE *infile = NULL;
    FILE *outfile = NULL;

    if (argc != 3) {
        printf("Error: incorrect number of arguments\n");
        exit(4);
    }

    infile = fopen(argv[1], "r");
    outfile = fopen(argv[2], "w");
    //opens input .asm file and output .obj file
    if (!infile || !outfile) {
        printf("Error: cannot open file\n");
        exit(4);
    }

    pass1(infile);
    rewind(infile);
    pass2(infile, outfile);

    fclose(infile);
    fclose(outfile);
    return 0;
}

//PASS1 - it builds the symbol table and validate labels
//tracks the LC(location counter), record label->address mapping, detect duplicate labels
void pass1(FILE *infile)
{
    char line[MAX_LINE_LENGTH + 1];
    char *label, *opcode, *arg1, *arg2, *arg3, *arg4;
    int ret;
    int LC = 0;
    int started = 0; //turns on to 1 when .ORIG is found 

    do {
        ret = readAndParse(infile, line, &label, &opcode, &arg1, &arg2, &arg3, &arg4);
        //tokenizes each line into label, opcode, arg1, arg2, arg3, arg4
        if (ret == DONE || ret == EMPTY_LINE)
            continue;

        if (!strcmp(opcode, ".orig")) {
            LC = toNum(arg1);
            started = 1;
            continue;
        }//when .orig is found, set LC to the starting address

        if (!started) {
            printf("Error: instruction before .ORIG\n");
            exit(4);
        }

        if (!strcmp(opcode, ".end")) {
            break;
        }//stops assembly process when .end is found

        if (label[0] != '\0') {
            if (symbolExists(label)) {
                printf("Error: duplicate label %s\n", label);
                exit(4);
            }//prints error message and exits if duplicate label is found
            addSymbol(label, LC);//adds label and its address to the symbol table
        }

        LC += getLCIncrement(opcode, arg1);
        //instruction increments LC by 1
        //.blkw increments LC by the number specified in arg1
        //.stringz increments LC by the length of the string + 1 for null terminator

    } while (ret != DONE);
}

///getSymbolAddress
//returns the address of the given label from the symbol table
int getSymbolAddress(const char *label)
{
    for (int i = 0; i < symbolCount; i++) {
        if (!strcmp(symbolTable[i].label, label))
            return symbolTable[i].address;
    }
    printf("Error: undefined label %s\n", label);
    exit(4);
}

int isRegister(char *r)
{
    return r[0] == 'r' && r[1] >= '0' && r[1] <= '7' && r[2] == '\0';
}//checks if the argument is a register

int regNumber(char *r)
{
    return r[1] - '0';
}//returns the register number from the register string

int pcOffset(int targetAddr, int LC, int bits)
{
    int offset = targetAddr - (LC + 1);//PCoffset is calculated from the next instruction address
    int max = (1 << (bits - 1)) - 1;
    int min = -(1 << (bits - 1));

    if (offset < min || offset > max) {
        printf("Error: PCoffset out of range\n");
        exit(4);
    }
    return offset & ((1 << bits) - 1);
}//calculates the PC offset


//PASS2
void pass2(FILE *infile, FILE *outfile)
{
    char line[MAX_LINE_LENGTH + 1];
    char *label, *opcode, *arg1, *arg2, *arg3, *arg4;
    int ret;
    int LC = 0;

    do {
        ret = readAndParse(infile, line, &label, &opcode, &arg1, &arg2, &arg3, &arg4);

        if (ret == DONE || ret == EMPTY_LINE)
            continue;
        //.ORIG
        if (!strcmp(opcode, ".orig")) {
            LC = toNum(arg1);
            fprintf(outfile, "0x%04X\n", LC & 0xFFFF);//writes starting address to output file
            continue;
        }

        //.END
        if (!strcmp(opcode, ".end"))
            break;

        //.FILL
        if (!strcmp(opcode, ".fill")) {
            int value;
            if(arg1[0] == '#'|| arg1[0] == 'x') {
                value = toNum(arg1);
            } else {
                value = getSymbolAddress(arg1);
            }

            fprintf(outfile, "0x%04X\n", value & 0xFFFF);
            LC++;
            continue;
        }

        unsigned short instr = 0;

        //ADD
        if (!strcmp(opcode, "add")) {
            instr = 0x1 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;

            if (isRegister(arg3)) {
                instr |= regNumber(arg3);
            } else {
                instr |= 1 << 5;
                instr |= toNum(arg3) & 0x1F;
            }
        }

        //AND
        else if (!strcmp(opcode, "and")) {
            instr = 0x5 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;

            if (isRegister(arg3)) {
                instr |= regNumber(arg3);
            } else {
                instr |= 1 << 5;
                instr |= toNum(arg3) & 0x1F;
            }
        }

        //NOT
        else if (!strcmp(opcode, "not")) {
            instr = 0x9 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;
            instr |= 0x3F;
        }

        //BR
        else if (!strncmp(opcode, "br", 2)) {
            instr = 0x0 << 12;

            if (strchr(opcode, 'n')) instr |= 1 << 11;
            if (strchr(opcode, 'z')) instr |= 1 << 10;
            if (strchr(opcode, 'p')) instr |= 1 << 9;
            if (!strcmp(opcode, "br")) instr |= 0xE00; // nzp

            int target = getSymbolAddress(arg1);
            instr |= pcOffset(target, LC, 9);
        }

        //JMP,RET
        else if (!strcmp(opcode, "jmp")) {
            instr = 0xC << 12; //jmp and ret have the same opcode
            instr |= regNumber(arg1) << 6;
        }
        else if (!strcmp(opcode, "ret")) {
            instr = 0xC << 12;
            instr |= 7 << 6;   // JMP R7
        }

        //LEA
        else if (!strcmp(opcode, "lea")) {
            instr = 0xE << 12;
            instr |= regNumber(arg1) << 9;
            int target = getSymbolAddress(arg2);
            instr |= pcOffset(target, LC, 9);
        }

        // LDB
        else if (!strcmp(opcode, "ldb")) {
            instr = 0x2 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;
            instr |= toNum(arg3) & 0x3F;
        }

        // LDW
        else if (!strcmp(opcode, "ldw")) {
            instr = 0x6 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;
            instr |= toNum(arg3) & 0x3F;
        }

        // STB
        else if (!strcmp(opcode, "stb")) {
            instr = 0x3 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;
            instr |= toNum(arg3) & 0x3F;
        }

        // STW
        else if (!strcmp(opcode, "stw")) {
            instr = 0x7 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;
            instr |= toNum(arg3) & 0x3F;
        }

        //TRAP
        else if (!strcmp(opcode, "trap")) {
            instr = 0xF << 12;
            instr |= toNum(arg1) & 0xFF;
        }
        
        //JSR, JSRR
        else if (!strcmp(opcode, "jsr")) {
            instr = 0x4 << 12;
            instr |= 1 << 11;
            int target = getSymbolAddress(arg1);
            instr |= pcOffset(target, LC, 11);
        }

        else if (!strcmp(opcode, "jsrr")) {
            instr = 0x4 << 12;
            instr |= regNumber(arg1) << 6;
        }

        //SHF and its variations
        else if (!strcmp(opcode, "shf")) {
            instr = 0xD << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;

            if (!strcmp(arg3, "lshf")) {
                instr |= 0 << 5;
                instr |= 0 << 4;
            }
            else if (!strcmp(arg3, "rshfl")) {
                instr |= 0 << 5;
                instr |= 1 << 4;
            }
            else if (!strcmp(arg3, "rshfa")) {
                instr |= 1 << 5;
                instr |= 1 << 4;
            }
            else {
                printf("Error: invalid shift type\n");
                exit(4);
            }
            instr |= toNum(arg4) & 0xF;
        }
        //RTI
        else if (!strcmp(opcode, "rti")) {
            instr = 0x8 << 12;
        }

        //NOP
        else if (!strcmp(opcode, "nop")) {
            instr = 0x0;
        }

        //XOR
        else if (!strcmp(opcode, "xor")) {
            instr = 0x9 << 12;
            instr |= regNumber(arg1) << 9;
            instr |= regNumber(arg2) << 6;

            if (isRegister(arg3)) {
                instr |= regNumber(arg3);
            } else {
                instr |= 1 << 5;
                instr |= toNum(arg3) & 0x1F;
            }
        }

        //HALT
        else if (!strcmp(opcode, "halt")) {
            instr = 0xF025;
        }

        else {
            printf("Error: unsupported opcode %s\n", opcode);
            exit(4);
        }

        fprintf(outfile, "0x%04X\n", instr);
        LC++;

    } while (ret != DONE);
}


/////////////////////SYMBOL TABLE FUNCTIONS
int symbolExists(const char *label)
{
    for (int i = 0; i < symbolCount; i++) {
        if (!strcmp(symbolTable[i].label, label))
            return 1;
    }
    return 0;
}

void addSymbol(const char *label, int address)
{
    if (symbolCount >= MAX_SYMBOLS) {
        printf("Error: symbol table overflow\n");
        exit(4);
    }
    strcpy(symbolTable[symbolCount].label, label);
    symbolTable[symbolCount].address = address;
    symbolCount++;
}

////////////LC INCREMENT FUNCTION
int getLCIncrement(const char *opcode, const char *arg1)
{
    if (isOpcode((char *)opcode))
        return 1;

    if (!strcmp(opcode, ".blkw"))
        return toNum((char *)arg1);

    if (!strcmp(opcode, ".stringz"))
        return strlen(arg1) - 1;

    return 0;
}

//OPCODE CHECKER
int isOpcode(char *str)
{
    const char *opcodes[] = {
        "add","and","br","brn","brz","brp","brnz","brnp","brzp","brnzp",
        "jmp","jsr","jsrr","ldb","ldw","lea",
        "not","ret","rti","stb","stw","trap",
        "halt","nop"
    };

    for (int i = 0; i < (int)(sizeof(opcodes)/sizeof(opcodes[0])); i++) {
        if (!strcmp(str, opcodes[i]))
            return 1;
    }
    return 0;
}

//from the reference sheet
int toNum(char *pStr)
{
    char *t_ptr;
    char *orig_pStr;
    int t_length, k;
    int lNum, lNeg = 0;
    long int lNumLong;

    orig_pStr = pStr;
    if (*pStr == '#') {
        pStr++;
        if (*pStr == '-') {
            lNeg = 1;
            pStr++;
        }
        t_ptr = pStr;
        t_length = strlen(t_ptr);
        for (k = 0; k < t_length; k++) {
            if (!isdigit(*t_ptr)) {
                printf("Error: invalid decimal operand, %s\n", orig_pStr);
                exit(4);
            }
            t_ptr++;
        }
        lNum = atoi(pStr);
        if (lNeg) lNum = -lNum;
        return lNum;
    }
    else if (*pStr == 'x') {
        pStr++;
        if (*pStr == '-') {
            lNeg = 1;
            pStr++;
        }
        t_ptr = pStr;
        t_length = strlen(t_ptr);
        for (k = 0; k < t_length; k++) {
            if (!isxdigit(*t_ptr)) {
                printf("Error: invalid hex operand, %s\n", orig_pStr);
                exit(4);
            }
            t_ptr++;
        }
        lNumLong = strtol(pStr, NULL, 16);
        lNum = (lNumLong > INT_MAX) ? INT_MAX : lNumLong;
        if (lNeg) lNum = -lNum;
        return lNum;
    }
    else {
        printf("Error: invalid operand, %s\n", orig_pStr);
        exit(4);
    }
}

//readAndParse function from the reference sheet
int readAndParse(FILE *pInfile, char *pLine, char **pLabel, char **pOpcode, char **pArg1, char **pArg2, char **pArg3, char **pArg4)
{
    char *lPtr;
    int i;

    if (!fgets(pLine, MAX_LINE_LENGTH, pInfile))
        return DONE;

    for (i = 0; i < (int)strlen(pLine); i++)
        pLine[i] = tolower(pLine[i]);

    *pLabel = *pOpcode = *pArg1 = *pArg2 = *pArg3 = *pArg4 =
        pLine + strlen(pLine);

    lPtr = pLine;
    while (*lPtr != ';' && *lPtr != '\0' && *lPtr != '\n')
        lPtr++;
    *lPtr = '\0';

    if (!(lPtr = strtok(pLine, "\t\n ,")))
        return EMPTY_LINE;

    if (!isOpcode(lPtr) && lPtr[0] != '.') {
        *pLabel = lPtr;
        if (!(lPtr = strtok(NULL, "\t\n ,")))
            return OK;
    }

    *pOpcode = lPtr;
    if (!(lPtr = strtok(NULL, "\t\n ,"))) return OK;
    *pArg1 = lPtr;
    if (!(lPtr = strtok(NULL, "\t\n ,"))) return OK;
    *pArg2 = lPtr;
    if (!(lPtr = strtok(NULL, "\t\n ,"))) return OK;
    *pArg3 = lPtr;
    if (!(lPtr = strtok(NULL, "\t\n ,"))) return OK;
    *pArg4 = lPtr;

    return OK;
}
