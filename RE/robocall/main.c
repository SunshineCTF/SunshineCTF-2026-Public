#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>

int userData[10] = {0};
#define PLAN_TYPE userData[0]
#define LOGGED_IN userData[1]

int be_annoying = 2;

// --- Flag layout: the flag is scattered as 4-byte chunks, each parked at a stack depth
// that the player reaches by COMBINING phone-menu loops (scream / report-outage / technical).
// chunk k sits at choice's address minus CHUNK_DEPTH[k]; those depths are exactly the loop
// combinations that land cancel_plan's leaked int on them. Recalibrate FLAG_CBASE with
// calibrate.sh if the build's stack frames change.
#define N_CHUNKS 13
static const int CHUNK_DEPTH[N_CHUNKS] = {
  1024, 1152, 1312, 1392, 1440, 1600, 1680, 1728, 1888, 1968, 2016, 2048, 2176
};
#define FLAG_CBASE 6620

// --- libc-free console I/O (printf/scanf keep ~1KB of scratch on the stack, which would erase the flag) ---
static void raw_print(const char *s){ long n=0; while(s[n]) n++; if(n) write(1, s, n); }
static void raw_eprint(const char *s){ long n=0; while(s[n]) n++; if(n) write(2, s, n); }
static void raw_print_int(int v){ char t[16]; int n=0, k=0; char o[20]; unsigned u; if(v<0){ o[k++]='-'; u=(unsigned)(-(long)v); } else u=(unsigned)v; if(!u) t[n++]='0'; while(u){ t[n++]=(char)('0'+u%10); u/=10; } while(n) o[k++]=t[--n]; write(1, o, k); }
static char* raw_readline(char *buf, int cap){ int i=0; char c; long r; while(i<cap-1){ r=read(0, &c, 1); if(r<=0){ if(i==0) _exit(0); break; } if(c=='\n') break; buf[i++]=c; } buf[i]=0; return buf; }
// Mimics sscanf(s,"%d",out): only writes *out when a number is present, so a non-numeric
// answer leaves the (uninitialised) variable holding whatever was already on the stack.
static int raw_parse_int(const char *s, int *out){ int i=0; while(s[i]==' '||s[i]=='\t') i++; int sign=1; if(s[i]=='-'){ sign=-1; i++; } else if(s[i]=='+') i++; if(s[i]<'0'||s[i]>'9') return 0; long v=0; while(s[i]>='0'&&s[i]<='9'){ v=v*10+(s[i]-'0'); i++; } *out=(int)(sign*v); return 1; }

#define WASTE_TIME(sec, nsec) nanosleep(&(const struct timespec){sec * be_annoying, nsec}, NULL)

//TO_DELETE// typedef int (*intCallerNoArgs)(void);

// Function prototypes
uint64_t get_random_number(void);
int initial_call(void);
int initial_email(void);
int scream(int volume);
int start_position(void);
int start_service(void);
int report_outage(void);
int technical_support(void);
int billing_department(void);
int upgrade_or_change(void);
int other_inquiries(void);
int get_a_fun_fact(void);
int speak_with_an_operator(void);
int cancel_plan(void);
int place_flag(void);
int payment_info(void);
int login_roleplay(void);
int prompt(char* prompt, char* input, int buffer);


// Random Number Generation
// Note that this rng only works on linux
uint64_t get_random_number(void) {
	int fd = open("/dev/urandom", O_RDONLY);
	if (fd < 0) {
		raw_eprint("Failed to open /dev/urandom. (challenge not functioning as intended)\n");
		return 1; // Non-random output upon fail.
	}
	uint64_t randomNumber = 0;
	read(fd, &randomNumber, sizeof(randomNumber));
	close(fd);
	return randomNumber;
}


// Get a fun fact
int get_a_fun_fact(void) {
  
  switch (get_random_number() % 11) {
    case 1: {
      raw_print("Premium Cable Inc has commited millions of dollars to providing disadvantaged communities and at-need children across the solar system with the internet they need to pursue an education in partnership with the OLPC program.\n");
      WASTE_TIME(1,0);
      break;
    }
    
    case 2: {
      raw_print("We here at Premium Cable Inc make a commitment to putting the customer first!\n");
      WASTE_TIME(1,0);
      break;
    }

    case 3: {
      raw_print("Premium Cable Inc used to be a part of CableCast, we hope to continue their customer service excellence.\n");
      WASTE_TIME(1,0);
      break;
    }

    case 4: {
      raw_print("Did you know that Premium Cable Inc is reported by independent outlets to be the most reliable data service in the solar system?\n");
      WASTE_TIME(1,0);
      break;
    }
    case 5: {
      raw_print("Premium Cable Inc is a people first company, we have commited to giving a share of our sales to blind awareness communities.\n");
      WASTE_TIME(1,0);
      break;
    }
    case 6: {
      raw_print("Premium Cable Inc is an equal opportunity employer. Working with us helps empower those in need and give them a place to work.\n");
      WASTE_TIME(1,0);
      break;
    }
    case 7: {
      raw_print("By shopping with Premium Cable Inc you are helping us plant forests to save Earth, Thank you for your contributions!\n");
      WASTE_TIME(1,0);
      break;
    }

    case 8: {
      raw_print("By shopping with Premium Cable Inc you are helping us fund our efforts to be carbon negative, Thanks for your contributions!\n");
      WASTE_TIME(1,0);
      break;
    }

    case 9: {
      raw_print("We here at Premium Cable Inc commit a portion of our profits to help fund Sweetums Cares, a non-profit group that puts umbrella hats on homeless people when it rains.");
      WASTE_TIME(1,0);
      break;
    }

    case 10: {
      raw_print("By shopping with Premium Cable Inc you are contributing to our reFREEEZE fund! Thank you for helping cool Earth! With this fund we plan to reFREEZE the melted ice at the equator and ship it back to the artic\n");
      WASTE_TIME(1,0);
      break;
    }

    default: {
	scream(11);
	raw_print("\e[31mDon't let your frustration get the best of you!\e[0m\n\n");
	break;
    }
  }

  return 0;
}


// Place flag
// Potentiall modify to do stuff when placing so it feels real.
int place_flag(void) {
  char buffer[8192];
  char flagbytes[64];
  int i, j;

  for(i = 0; i < 8192; i++) buffer[i] = 0;

  int fd = open("flag.txt", O_RDONLY);
  if(fd < 0) {
    raw_eprint("\e[31mflag.txt file missing from the current directory.\e[0m\n");
    _exit(1);
  }

  int n = read(fd, flagbytes, 60);
  close(fd);
  if(n < 0) n = 0;

  // Scatter the flag: chunk k (flagbytes[4k..4k+3]) goes to buffer + CBASE - CHUNK_DEPTH[k],
  // i.e. the stack slot cancel_plan's leaked int lands on after building CHUNK_DEPTH[k] bytes
  // of stack via the menu loops. Reachable only by combining loops, not by one alone.
  for(i = 0; i < N_CHUNKS && i * 4 < n; i++) {
    char *dst = buffer + (FLAG_CBASE - CHUNK_DEPTH[i]);
    for(j = 0; j < 4 && i * 4 + j < n; j++) dst[j] = flagbytes[i * 4 + j];
  }

  return 0;
}


// Main
int main(void) {
  char input[256];
  int choice = 0;
  
  place_flag();
  PLAN_TYPE = 1;
  LOGGED_IN = 0;

  raw_print("\e[31mYour goal is to cancel your subscription to Premium Cable Inc, an internet, TV, and cell connection provider.\e[0m\n\n");

  // For the player to skip the time wasting once they have RE'ed the challenge. Needed to finish on competition host connections with a time limit.
  raw_print("Press enter to start.");
  raw_readline(input, sizeof(input));
  raw_parse_int(input, &choice);
  if(choice == 42) be_annoying = 0;

  start_position();

  return 0;
}


// Start Position
int start_position(void) {
  char input[256];
  int choice = 0;
  LOGGED_IN = 0;
  
  raw_print("1. Call Premium Cable Inc.\n");
  raw_print("2. Email Premium Cable Inc.\n");
  raw_print("3. Scream in a mix of frustration and hatred towards the FTC.\n");
  
  for(;choice > 3 || choice < 1;) {
    if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
    raw_parse_int(input, &choice);
    if(choice > 3 || choice < 1) raw_print("That is an invalid input, please enter a number 1 through 3.\n");
  }
  
  switch(choice) {
    case 1: {
      return initial_call();
      break;
    }
    
    case 2: {
      return initial_email();
      break;
    }

    case 3: {
      raw_print("On a scale of 1 to 10 how frustrated are you?\n");
      raw_readline(input, sizeof(input));
      raw_parse_int(input, &choice);
      scream(choice % 11);
      
      // Remove this if it makes everything too easy. Could be funny if screaming is the answer.
      start_position();
      break;
    }
  }

  return 0;
}


// Call branch
// Initial Call
int initial_call(void) {
  char input[256];
  int choice = 0;

  prompt("Ring ring ring...\n", NULL, 0);
  prompt("Thanks for calling Premium Cable Inc!\n", NULL, 0);
  prompt("This call is being recored for quaility assurance and training purposes.\n", NULL, 0);
  for(;choice > 6 || choice < 1;) {
    raw_print("If you are looking to start a plan with us, please press 1.\n");
    WASTE_TIME(1,0);
    raw_print("If you are looking to report a service outage, please press 2.\n");
    WASTE_TIME(1,0);
    raw_print("For the billing department, please press 3.\n");
    WASTE_TIME(1,0);
    raw_print("For techincal support, please press 4.\n");
    WASTE_TIME(1,0);
    raw_print("To upgrade or change your service, please press 5.\n");
    WASTE_TIME(1,0);
    raw_print("For all other inquiries or to speak to a representitive, please press 6.\n");
    WASTE_TIME(1,0);
    raw_print("To hear these options again, please press 7.\n");

    prompt(NULL, input, sizeof(input));
    raw_parse_int(input, &choice);
    if(choice > 7 || choice < 1) raw_print("That is an invalid input, please enter a number 1 through 7.\n");

  }

  switch(choice) {
    case 1: {
      return start_service();
      break;
    }
    
    case 2: {
      return report_outage();
      break;
    }

    case 3: {
      return billing_department();
      break;
    }
    
    case 4: {
      return technical_support();
      break;
    }

    case 5: {
      return upgrade_or_change();
      break;
    }

    case 6: {
      return other_inquiries();
      break;
    }

  }

  return 0;

}


// Start Service
int start_service(void) {
  char input[256];
  int choice;

  raw_print("We are happy to help you start a plan with us!\n");
  WASTE_TIME(1,0);
  get_a_fun_fact();
  prompt("Please enter the address you would like service to see the plans we can offer you!", input, sizeof(input));
  WASTE_TIME(1,0);
  raw_print("Looks like we have three great offers for your location.\n");
  WASTE_TIME(1,0);
  raw_print("Press 1 to select our premium cable only plan for $73.88 a month.\n");
  WASTE_TIME(1,0);
  raw_print("Press 2 to select our premium interplanet internet plan for $122.78 a month.\n");
  WASTE_TIME(1,0);
  raw_print("Press 3 to select the bundled premium cable and interplanet internet for a discounted $198.98 a month.\n");

  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  switch(choice) {
    case 1: {
      raw_print("You've selected the basic cable plan.\n");
      WASTE_TIME(1,0);
      PLAN_TYPE = 1;
      break;
    }
    
    case 2: {
      raw_print("You've selected the basic interplanet internet plan.\n");
      WASTE_TIME(1,0);
      PLAN_TYPE = 2;
      break;
    }

    default: {
      raw_print("You've selected the bundled cable and interplanet internet plan.\n");
      WASTE_TIME(1,0);
      PLAN_TYPE = 3;
      break;
    }
  }

  prompt("In a momment you will be asked for your account information so we can set up your account\n", NULL, 0);
  prompt("Please enter the phone number you want associated with your account.\n", input, sizeof(input));
  prompt("Please enter the address you want service at.\n", input, sizeof(input));
  prompt("Please enter the name of your first pet.\n", input, sizeof(input));
  prompt("Account creation sucessful!\n", NULL, 0);
  LOGGED_IN = 1;

  raw_print("In a momment you will be asked for your payment information so we can set billing\n");
  WASTE_TIME(1,0);
  payment_info();
  raw_print("Plan purchase complete, thanks for shopping with us!\n");
  WASTE_TIME(1,0);
	
  raw_print("\e[31mOh no, now you have two plans to cancel, this is just getting worse.\e[0m\n\n"); // Maybe need to fix this for the upgrade route

  return 0;
}


// Report Outage
int report_outage(void) {
  char input[256];
  int choice;

  raw_print("Thanks for helping us work towards a ZERO outage network!\n");
  WASTE_TIME(1,0);
  raw_print("Please report the outage address:\n");
  WASTE_TIME(1,0);
  raw_readline(input, sizeof(input));
  WASTE_TIME(1,0);
  raw_print("Thanks for reporting the outage!\n");
  WASTE_TIME(1,0);
  raw_print("Goodbye!\n");
  WASTE_TIME(1,0);

  return start_position();
}


// Billing Department
int billing_department(void) {
  char input[256];
  int choice;

  raw_print("You've reached the billing department\n");
  WASTE_TIME(1,0);

  login_roleplay();

  raw_print("If you are here to pay an unpaid bill press 1.\n");
  WASTE_TIME(1,0);
  raw_print("If you would like to update which card you are billed from press 2.\n");
  WASTE_TIME(1,0);

  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  switch(choice) {
    case 1: {
      raw_print("In a moment you will be asked for your payment information, by continuing you agree to the autopay terms and conditions that can be found on our website.\n");
      WASTE_TIME(1,0);
      break;
    }
    
    case 2: {
      raw_print("Enter the updated card information:\n");
      WASTE_TIME(1,0);
      break;
    }

    default: {
      return billing_department();
      break;
    }
  }

  payment_info();
  
  raw_print("Payment information submitted\n");
  WASTE_TIME(1,0);

  return start_position();
}


// Technical Support
int technical_support(void) {
  char input[256];
  int choice;

  raw_print("Thanks for calling techincal support!\n");
  WASTE_TIME(1,0);
  raw_print("If you would like to report an outage please press 1.\n");
  WASTE_TIME(1,0);
  raw_print("If you need equipment replaced press 2.\n");
  WASTE_TIME(1,0);

  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  switch(choice) {
    case 1: {
      report_outage();
      break;
    }
    
    case 2: {
      login_roleplay();
      raw_print("New equipment will be send to the address we have on file at cost of $54.96\n");
      WASTE_TIME(1,0);
      break;
    }

    default: {
      return technical_support();
      break;
    }
  }

  return start_position();
}


// Upgrade or Change
int upgrade_or_change(void) {
  char input[256];
  int choice;

  get_a_fun_fact();
  raw_print("We are always happy to help you upgrade your plan!\n");
  WASTE_TIME(1,0);
  raw_print("If you would like to upgrade to the bundled premium cable and INTERplaNET internet for a discounted $198.98 a month, press 1.\n");
  WASTE_TIME(1,0);
  raw_print("To modify your plan to one of the other plan options you will need to recreate your customer account by pressing 2.\n");
  WASTE_TIME(1,0);

  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  if(LOGGED_IN == 0) login_roleplay();
  
  switch(choice) {
    case 1: {
      if(PLAN_TYPE != 3) {
        raw_print("You're plan has been upgraded, thanks for working with us! Have a great day!!!\n");
        WASTE_TIME(1,0);
        PLAN_TYPE = 3;
        start_position();
      } else {
        raw_print("You already have the best plan! That's great news!\n");
        WASTE_TIME(1,0);
      }        
      break;
    }
    
    case 2: {
      raw_print("Your old account will be deleted as soon as the first payment from the new account is received.\n");
      WASTE_TIME(1,0);
      return start_service();
      WASTE_TIME(1,0);
      break;
    }

    default: {
      return upgrade_or_change();
      break;
    }
  }

  return start_position(); // Should never get run
}


// Other Inquiries
int other_inquiries(void) {
  char input[256];
  int choice;

  get_a_fun_fact();
  raw_print("Here at Premium Cable Inc we do our best to answer all of your questions.\n");
  WASTE_TIME(1,0);
  raw_print("If you would like to refer a friend press 1.\n");
  WASTE_TIME(1,0);
  raw_print("To cancel your plan with us press 2.\n");
  WASTE_TIME(1,0);
  raw_print("To speak with an operator press 3.\n");
  WASTE_TIME(1,0);

  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  switch(choice) {
    case 1: {
      raw_print("Please enter the phone number of the friend you would like to refer and we will reach out to them. Referrals give you $5 off of your next payment.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      WASTE_TIME(1,0);
      raw_print("Thanks for making a referral!\n");
      WASTE_TIME(1,0);
      break;
    }
    
    case 2: {
      cancel_plan();
      break;
    }
    
    case 3: {
      speak_with_an_operator();
      break;
    }

    default: {
      return speak_with_an_operator();
      break;
    }
  }

}


// Cancel Plan
int cancel_plan(void) {
  char input[512];
  int choice;

  if(LOGGED_IN == 0) login_roleplay();

  get_a_fun_fact();
  raw_print("With this said, are you sure you want to stop working with us?\n");
  WASTE_TIME(1,0);
  raw_print("Press 1 for no.\n");
  WASTE_TIME(1,0);
  raw_print("Press 8 for yes.\n");
  WASTE_TIME(1,0);
  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);
  
  if(choice == 1) return start_position();

  raw_print("Are you not sure?\n");
  WASTE_TIME(1,0);
  raw_print("Press 1 for no.\n");
  WASTE_TIME(1,0);
  raw_print("Press 8 for yes.\n");
  WASTE_TIME(1,0);
  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);
  raw_print("You've entered \""); raw_print_int(choice); raw_print("\", are you sure?\n");

  if(choice != 1) return start_position();
  
  raw_print("Please tell us why you don't want to continue your service:\n");
  WASTE_TIME(1,0);
  raw_print("Press 1 if your service isn't meeting your standards.\n");
  WASTE_TIME(1,0);
  raw_print("Press 2 if you have an outage.\n");
  WASTE_TIME(1,0);
  raw_print("Press 3 if you have technical issues.\n");
  WASTE_TIME(1,0);
  raw_print("Press 4 if the price is outside of your budget.\n");
  WASTE_TIME(1,0);
  raw_print("Press 5 to enter your own reason.\n");
  WASTE_TIME(1,0);
  if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
  raw_parse_int(input, &choice);
  WASTE_TIME(1,0);

  switch(choice) {
    case 1: {
      upgrade_or_change();
      break;
    }
    
    case 2: {
      report_outage();
      break;
    }
    
    case 3: {
      technical_support();
      break;
    }
    
    case 4: {
      get_a_fun_fact();
      cancel_plan();
      break;
    }
    
    case 5: {
      raw_print("Please tell us why you don't want to work with the best cable and internet service in the the solar system.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      WASTE_TIME(1,0);

      get_a_fun_fact();
      raw_print("With this said, are you sure you want to stop working with us?\n");
      WASTE_TIME(1,0);
      raw_print("Press 8 for no.\n");
      WASTE_TIME(1,0);
      raw_print("Press 3 for yes.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      raw_parse_int(input, &choice);
      WASTE_TIME(1,0);
      if(choice != 3) return start_position();

      raw_print("We just want to know why you don't want to work with the number one data service in the solar system.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      WASTE_TIME(1,0);

      get_a_fun_fact();
      raw_print("With this said, are you sure you want to stop working with us?\n");
      WASTE_TIME(1,0);
      raw_print("Press 3 for no.\n");
      WASTE_TIME(1,0);
      raw_print("Press 0 for yes.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      raw_parse_int(input, &choice);
      WASTE_TIME(1,0);
      if(choice != 0) return start_position();

      raw_print("Please tell us why you don't want to work with the most environmentally conscious data service in the the solar system.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      WASTE_TIME(1,0);

      get_a_fun_fact();
      raw_print("With this said, are you unsure you want to stop working with us?\n");
      WASTE_TIME(1,0);
      raw_print("Press 0 for no.\n");
      WASTE_TIME(1,0);
      raw_print("Press 5 for yes.\n");
      WASTE_TIME(1,0);
      if(raw_readline(input, sizeof(input)) == NULL) raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
      raw_parse_int(input, &choice);
      WASTE_TIME(1,0);
      if(choice != 0) return start_position();

      raw_print("Understood, we are sad to be parting ways with you and to no longer have you a part of our green initiative, transferring you to an operator for canceling your plan...\n");
      WASTE_TIME(1,0);
      speak_with_an_operator();
      break;
    }

    default: {
      return start_position();
      break;
    }
  }

  return start_position();
}


// Speak with operator
int speak_with_an_operator(void) {
  raw_print("Transferring you to speak with one of our trusted operators...\n");
  WASTE_TIME(1,0);
  raw_print("Ring ring ring!\n");
  WASTE_TIME(1,0);
  raw_print("Ring ring ring!\n");
  WASTE_TIME(1,0);
  raw_print("Ring ring ring!\n");
  WASTE_TIME(1,0);
  raw_print("Ring ring ring!\n");
  WASTE_TIME(1,0);
  raw_print("It appears all of our Cable Ambassadors are busy helping other customers at this moment, please hold.\n");
  WASTE_TIME(1,0);

  for(;1;) { // :)
    raw_print("***hold music***\n");
    WASTE_TIME(3,0);
    if(get_random_number() % 4 == 0) get_a_fun_fact();
    if(get_random_number() % 100 == 0) {
      raw_print("Call dropped\n");
      return start_position();
    }
  }

}


// Payment Information
int payment_info(void) {
  char input[256];
  int choice;

  prompt("Please enter your credit card number.", input, sizeof(input));
  prompt("Please enter your cards security code.", input, sizeof(input));
  prompt("Please enter the name on the card.", input, sizeof(input));
  prompt("Please enter the expiration date on your card.", input, sizeof(input));

  return 0;
}


// Login Roleplay
int login_roleplay(void) {
  char input[256];

  prompt("In a momment you will be asked for your account information so we can look up your account\n", NULL, 0);
  prompt("Please enter the phone number associated with your account.", input, sizeof(input));
  prompt("Please enter the address we have on file.", input, sizeof(input));
  prompt("Please enter the name of your first pet.", input, sizeof(input));
  prompt("Login Sucessful!\n", NULL, 0);

  LOGGED_IN = 1;

  return 0;
}


// Email branch
int initial_email(void) {
  prompt("You wait to hear back about that email\n", NULL, 0);
  return 0;
}


// Scream
int scream(int volume) { // Just letting out frustrations
  for (;volume; volume--) {
    raw_print("AAAA");
  }
  raw_print("\n");
  raw_print("In Space No One Can Hear You Scream\n");
  raw_print("\n");

  return 0;
}

int prompt(char* prompt, char* input, int buffer) {
	if(prompt != NULL) {
		raw_print(prompt); raw_print("\n");
	}

	if(input != NULL) {
		if(raw_readline(input, buffer) == NULL) {
			raw_print("\e[31mError with input. (challenge not functioning as intended)\e[0m\n");
		}
	}

	WASTE_TIME(1,0);
	return 0;
}

