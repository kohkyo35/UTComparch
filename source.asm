        .ORIG x3000

START	ADD R1, R0, #5    
        ADD R2, R0, #3     
        ADD R3, R1, R2    

        AND R4, R3, #7     
        AND R5, R1, R2    

        BRz ZERO	       

        ADD R6, R0, #9    
        BR DONE

ZERO	ADD R6, R0, #1      

DONE	HALT

        .END